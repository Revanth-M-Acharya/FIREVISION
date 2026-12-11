#include "firevision/building_state/bsm_occupancy_bridge.hpp"

#include <algorithm>
#include <utility>

namespace firevision::building_state {

namespace {

bool has_floor(const StaticBuildingModel& m, domain::ids::FloorId fid) noexcept {
    for (const auto& f : m.floors.floors) {
        if (f.id == fid) {
            return true;
        }
    }
    return false;
}

bool has_zone(const StaticBuildingModel& m, domain::ids::ZoneId zid) noexcept {
    for (const auto& z : m.zones.zones) {
        if (z.id == zid) {
            return true;
        }
    }
    return false;
}

double floor_elevation(const StaticBuildingModel& m, domain::ids::FloorId fid) noexcept {
    for (const auto& f : m.floors.floors) {
        if (f.id == fid) {
            return f.elevation.value();
        }
    }
    return 0.0;
}

FirefighterDutyStatus map_duty_status(const sensors::TrackedEntityRecord& t) noexcept {
    switch (t.movement_state) {
        case sensors::MovementState::Trapped:
        case sensors::MovementState::Stalled:
            return FirefighterDutyStatus::NeedsAssistance;
        case sensors::MovementState::ExitedBuilding:
        case sensors::MovementState::Evacuating:
            return FirefighterDutyStatus::Exiting;
        case sensors::MovementState::Stationary:
            return FirefighterDutyStatus::Staging;
        case sensors::MovementState::Moving:
        case sensors::MovementState::Ascending:
        case sensors::MovementState::Descending:
        case sensors::MovementState::Unknown:
            break;
    }
    return FirefighterDutyStatus::Engaged;
}

} // namespace

BsmOccupancyBridge::BsmOccupancyBridge(WorldStateManager& world_manager,
                                       std::string bridge_id)
    : world_manager_(world_manager),
      bridge_id_(bridge_id.empty() ? "bsm-occupancy-bridge" : std::move(bridge_id)) {}

std::size_t BsmOccupancyBridge::seed_exits(
    sensors::OccupancyIntelligenceEngine& engine) const {
    const auto& m = world_manager_.static_digital_model().model();
    std::size_t cnt = 0U;
    for (const auto& ex : m.infrastructure.exits) {
        sensors::ExitTarget target;
        target.exit_id = ex.id;
        target.floor_id = ex.floor_id;
        target.position =
            geometry::Point3D{ex.position.x, ex.position.y, floor_elevation(m, ex.floor_id)};
        target.label = ex.label;
        target.passable = ex.leads_exterior;
        engine.add_candidate_exit(std::move(target));
        ++cnt;
    }
    return cnt;
}

core::Status BsmOccupancyBridge::on_occupancy_updated(
    const sensors::OccupancyIntelligenceSnapshot& snapshot) {
    const auto& static_m = world_manager_.static_digital_model().model();
    std::lock_guard<std::mutex> lock(mutex_);

    for (const auto& t : snapshot.tracks) {
        if (!has_floor(static_m, t.floor_id)) {
            skipped_count_.fetch_add(1U, std::memory_order_relaxed);
            continue;
        }
        const domain::ids::ZoneId valid_zone =
            (t.zone_id.is_valid() && has_zone(static_m, t.zone_id))
                ? t.zone_id
                : domain::ids::ZoneId{};

        time::Timestamp ts = t.last_seen_at.nanoseconds() > 0U
                                 ? t.last_seen_at
                                 : time::Timestamp(1000ULL, time::ClockDomain::Steady);
        auto it = last_track_ts_.find(t.track_id);
        if (it != last_track_ts_.end() && ts.nanoseconds() <= it->second.nanoseconds()) {
            continue; // Skip duplicate unchanged timestamp for this track
        }
        last_track_ts_[t.track_id] = ts;

        DynamicObservationMeta meta;
        meta.source_id = bridge_id_;
        meta.provenance = t.simulated ? ProvenanceKind::SyntheticDemo
                                      : ProvenanceKind::VerifiedFacilityMap;
        meta.epistemic = t.simulated
                             ? EpistemicLabel::Simulated
                             : (t.stale ? EpistemicLabel::Stale : EpistemicLabel::Inferred);
        meta.confidence = std::min(1.0, std::max(0.0, t.confidence));
        meta.event_time = ts;
        meta.receive_time = ts;
        meta.evidence_id = snapshot.snapshot_sequence;

        if (t.role == sensors::TrackedPersonRole::Firefighter) {
            FirefighterDynamicState ff;
            ff.firefighter_id = domain::ids::FirefighterId(t.track_id);
            ff.floor_id = t.floor_id;
            ff.zone_id = valid_zone;
            ff.position = t.current_position;
            std::string callsign = t.callsign_or_label.empty()
                                       ? ("FF-" + std::to_string(t.track_id))
                                       : t.callsign_or_label;
            if (callsign.size() > kMaxDynamicStringBytes) {
                callsign.resize(kMaxDynamicStringBytes);
            }
            ff.callsign = std::move(callsign);
            ff.duty_status = map_duty_status(t);
            ff.meta = std::move(meta);

            const core::Status st = world_manager_.apply_firefighter_update(
                UpdateEnvelope{bridge_id_, next_env_seq_++}, ff);
            if (st.ok()) {
                firefighters_synced_.fetch_add(1U, std::memory_order_relaxed);
            } else {
                failed_count_.fetch_add(1U, std::memory_order_relaxed);
            }
        } else {
            OccupantDynamicState occ;
            occ.occupant_id = domain::ids::OccupantId(t.track_id);
            occ.floor_id = t.floor_id;
            occ.zone_id = valid_zone;
            occ.position = t.current_position;
            occ.estimated_count = std::max(1U, t.group_count);
            occ.mobility_impaired =
                sensors::is_vulnerable_role(t.role) || t.requires_assistance;
            occ.meta = std::move(meta);

            const core::Status st = world_manager_.apply_occupant_update(
                UpdateEnvelope{bridge_id_, next_env_seq_++}, occ);
            if (st.ok()) {
                occupants_synced_.fetch_add(1U, std::memory_order_relaxed);
            } else {
                failed_count_.fetch_add(1U, std::memory_order_relaxed);
            }
        }
    }
    return core::Status::success();
}

std::uint64_t BsmOccupancyBridge::occupants_synced() const noexcept {
    return occupants_synced_.load(std::memory_order_relaxed);
}

std::uint64_t BsmOccupancyBridge::firefighters_synced() const noexcept {
    return firefighters_synced_.load(std::memory_order_relaxed);
}

std::uint64_t BsmOccupancyBridge::skipped_count() const noexcept {
    return skipped_count_.load(std::memory_order_relaxed);
}

std::uint64_t BsmOccupancyBridge::failed_count() const noexcept {
    return failed_count_.load(std::memory_order_relaxed);
}

} // namespace firevision::building_state
