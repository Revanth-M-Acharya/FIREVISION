#include "firevision/building_state/bsm_fusion_sink.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace firevision::building_state {

namespace {

const FloorModel* find_floor(const StaticBuildingModel& m, domain::ids::FloorId fid) noexcept {
    for (const auto& f : m.floors.floors) {
        if (f.id == fid) {
            return &f;
        }
    }
    return nullptr;
}

const ZoneModel* find_zone(const StaticBuildingModel& m, domain::ids::ZoneId zid) noexcept {
    for (const auto& z : m.zones.zones) {
        if (z.id == zid) {
            return &z;
        }
    }
    return nullptr;
}

geometry::Polygon safe_zone_polygon(const FloorModel& fl, const ZoneModel& zn) {
    if (zn.boundary.vertices.size() >= 3U) {
        bool all_inside = true;
        const double min_x = fl.footprint.origin.x;
        const double min_y = fl.footprint.origin.y;
        const double max_x = min_x + fl.footprint.size.width.value();
        const double max_y = min_y + fl.footprint.size.height.value();
        for (const auto& pt : zn.boundary.vertices) {
            if (!std::isfinite(pt.x) || !std::isfinite(pt.y) || pt.x < min_x || pt.x > max_x ||
                pt.y < min_y || pt.y > max_y) {
                all_inside = false;
                break;
            }
        }
        if (all_inside) {
            return zn.boundary;
        }
    }
    const double ox = fl.footprint.origin.x;
    const double oy = fl.footprint.origin.y;
    const double w = std::max(0.5, std::min(2.0, fl.footprint.size.width.value() * 0.25));
    const double h = std::max(0.5, std::min(2.0, fl.footprint.size.height.value() * 0.25));
    geometry::Polygon p;
    p.vertices = {{ox, oy}, {ox + w, oy}, {ox + w, oy + h}, {ox, oy + h}};
    return p;
}

} // namespace

BsmFusionSink::BsmFusionSink(WorldStateManager& world_manager,
                             std::string sink_id,
                             double hazard_publish_threshold)
    : world_manager_(world_manager),
      sink_id_(sink_id.empty() ? "bsm-fusion-sink" : std::move(sink_id)),
      hazard_publish_threshold_(hazard_publish_threshold) {}

core::Status BsmFusionSink::on_fusion_updated(const sensors::FusionZoneSummary& summary) {
    const auto& static_m = world_manager_.static_digital_model().model();
    const ZoneModel* zn =
        summary.scope.zone_id.is_valid() ? find_zone(static_m, summary.scope.zone_id) : nullptr;
    if (zn == nullptr) {
        skipped_count_.fetch_add(1U, std::memory_order_relaxed);
        return core::Status::success();
    }
    const FloorModel* fl = find_floor(static_m, zn->floor_id);
    if (fl == nullptr) {
        skipped_count_.fetch_add(1U, std::memory_order_relaxed);
        return core::Status::success();
    }

    std::lock_guard<std::mutex> lock(mutex_);
    time::Timestamp ts = summary.assessed_at.nanoseconds() > 0U
                             ? summary.assessed_at
                             : time::Timestamp(1000ULL, time::ClockDomain::Steady);
    auto it = last_zone_ts_.find(zn->id);
    if (it != last_zone_ts_.end() && ts < it->second) {
        ts = it->second;
    }
    last_zone_ts_[zn->id] = ts;

    EnvironmentalZoneCondition cond;
    cond.zone_id = zn->id;
    cond.floor_id = zn->floor_id;
    cond.source_kind =
        summary.any_simulated ? EnvironmentSourceKind::Simulated : EnvironmentSourceKind::Modeled;
    cond.temperature = units::Temperature(std::max(0.0, summary.estimated_temperature_kelvin));
    cond.smoke_density = units::SmokeDensity(std::max(0.0, summary.estimated_smoke_density));
    cond.gas_concentration = units::GasConcentration(std::max(0.0, summary.estimated_co_ppm));
    const double vis_m =
        summary.estimated_smoke_density > 0.05
            ? std::max(0.5, 3.0 / summary.estimated_smoke_density)
            : 30.0;
    cond.visibility = units::Visibility(vis_m);
    cond.humidity = units::Humidity(45.0);
    cond.pressure = units::Pressure(101325.0);
    cond.gas_species = "CO";

    cond.meta.source_id = sink_id_;
    cond.meta.provenance = summary.any_simulated ? ProvenanceKind::SyntheticDemo
                                                 : ProvenanceKind::VerifiedFacilityMap;
    cond.meta.epistemic =
        summary.any_conflict
            ? EpistemicLabel::Conflicting
            : (summary.any_simulated ? EpistemicLabel::Simulated : EpistemicLabel::Inferred);
    cond.meta.confidence = std::min(1.0, std::max(0.0, summary.fire_confidence));
    cond.meta.event_time = ts;
    cond.meta.receive_time = ts;
    cond.meta.evidence_id = summary.assessment_sequence;

    core::Status st =
        world_manager_.update_zone_condition(UpdateEnvelope{sink_id_, next_env_seq_++}, std::move(cond));
    if (!st.ok()) {
        failed_count_.fetch_add(1U, std::memory_order_relaxed);
        return st;
    }

    const auto* fire_hyp = summary.find_hypothesis(sensors::FusionHypothesisKind::FireIgnition);
    const auto* smoke_hyp = summary.find_hypothesis(sensors::FusionHypothesisKind::SmokeSpread);
    const bool fire_valid =
        (summary.fire_probability >= hazard_publish_threshold_) &&
        (fire_hyp == nullptr || !fire_hyp->false_alarm.likely_false_alarm);
    const bool smoke_valid =
        (summary.smoke_probability >= hazard_publish_threshold_) &&
        (smoke_hyp == nullptr || !smoke_hyp->false_alarm.likely_false_alarm);

    const double max_haz = std::max(summary.fire_probability, summary.smoke_probability);
    if (fire_valid || smoke_valid) {
        HazardRegion hz;
        hz.id = domain::ids::HazardId(zn->id.value() * 16U + 1U);
        hz.floor_id = zn->floor_id;
        hz.zone_id = zn->id;
        hz.category = (summary.fire_probability >= summary.smoke_probability)
                          ? HazardCategory::Fire
                          : HazardCategory::Smoke;
        hz.source_kind = summary.any_simulated ? EnvironmentSourceKind::Simulated
                                               : EnvironmentSourceKind::Modeled;
        hz.footprint = safe_zone_polygon(*fl, *zn);
        hz.intensity = std::min(1.0, std::max(0.0, max_haz));
        hz.meta.source_id = sink_id_;
        hz.meta.provenance = summary.any_simulated ? ProvenanceKind::SyntheticDemo
                                                   : ProvenanceKind::VerifiedFacilityMap;
        hz.meta.epistemic =
            summary.any_conflict
                ? EpistemicLabel::Conflicting
                : (summary.any_simulated ? EpistemicLabel::Simulated : EpistemicLabel::Inferred);
        hz.meta.confidence = std::min(1.0, std::max(0.0, summary.fire_confidence));
        hz.meta.event_time = ts;
        hz.meta.receive_time = ts;
        hz.meta.evidence_id = summary.assessment_sequence;

        st = world_manager_.update_hazard_region(UpdateEnvelope{sink_id_, next_env_seq_++}, std::move(hz));
        if (!st.ok()) {
            failed_count_.fetch_add(1U, std::memory_order_relaxed);
            return st;
        }
    }

    applied_count_.fetch_add(1U, std::memory_order_relaxed);
    return core::Status::success();
}

std::uint64_t BsmFusionSink::applied_count() const noexcept {
    return applied_count_.load(std::memory_order_relaxed);
}

std::uint64_t BsmFusionSink::skipped_count() const noexcept {
    return skipped_count_.load(std::memory_order_relaxed);
}

std::uint64_t BsmFusionSink::failed_count() const noexcept {
    return failed_count_.load(std::memory_order_relaxed);
}

} // namespace firevision::building_state
