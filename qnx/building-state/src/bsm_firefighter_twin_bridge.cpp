#include "firevision/building_state/bsm_firefighter_twin_bridge.hpp"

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

FirefighterDutyStatus map_duty_status(const sensors::FirefighterDigitalTwinState& f) noexcept {
    if (f.needs_rescue_rit || f.comms.mayday_active || f.equipment.pass_alarm_active ||
        f.health == sensors::FirefighterBiometricHealth::CriticalIncapacitated) {
        return FirefighterDutyStatus::NeedsAssistance;
    }
    if (f.recall_recommended || f.mission.status == sensors::FirefighterMissionStatus::Exiting) {
        return FirefighterDutyStatus::Exiting;
    }
    switch (f.mission.status) {
        case sensors::FirefighterMissionStatus::Standby:
        case sensors::FirefighterMissionStatus::RITStandby:
            return FirefighterDutyStatus::Staging;
        case sensors::FirefighterMissionStatus::Assigned:
        case sensors::FirefighterMissionStatus::EnRoute:
            return FirefighterDutyStatus::Assigned;
        case sensors::FirefighterMissionStatus::InteriorAttack:
        case sensors::FirefighterMissionStatus::SearchAndRescue:
        case sensors::FirefighterMissionStatus::Ventilation:
        case sensors::FirefighterMissionStatus::Extraction:
            return FirefighterDutyStatus::Engaged;
        case sensors::FirefighterMissionStatus::EmergencyMayday:
            return FirefighterDutyStatus::NeedsAssistance;
        case sensors::FirefighterMissionStatus::Exiting:
            return FirefighterDutyStatus::Exiting;
    }
    return FirefighterDutyStatus::Engaged;
}

} // namespace

BsmFirefighterTwinBridge::BsmFirefighterTwinBridge(WorldStateManager& world_manager,
                                                   std::string bridge_id)
    : world_manager_(world_manager),
      bridge_id_(bridge_id.empty() ? "bsm-ff-twin-bridge" : std::move(bridge_id)) {}

std::size_t BsmFirefighterTwinBridge::seed_exits(
    sensors::FirefighterDigitalTwinEngine& engine) const {
    const auto& m = world_manager_.static_digital_model().model();
    std::size_t cnt = 0U;
    for (const auto& ex : m.infrastructure.exits) {
        sensors::ExitTarget t;
        t.exit_id = ex.id;
        t.floor_id = ex.floor_id;
        t.position = geometry::Point3D{ex.position.x, ex.position.y, floor_elevation(m, ex.floor_id)};
        t.label = ex.label;
        t.passable = ex.leads_exterior;
        engine.add_candidate_exit(std::move(t));
        ++cnt;
    }
    return cnt;
}

core::Status BsmFirefighterTwinBridge::on_firefighter_twin_updated(
    const sensors::SquadDigitalTwinSnapshot& snapshot) {
    const auto& static_m = world_manager_.static_digital_model().model();
    std::lock_guard<std::mutex> lock(mutex_);

    for (const auto& f : snapshot.firefighters) {
        if (!has_floor(static_m, f.floor_id)) {
            skipped_count_.fetch_add(1U, std::memory_order_relaxed);
            continue;
        }
        const domain::ids::ZoneId valid_zone =
            (f.zone_id.is_valid() && has_zone(static_m, f.zone_id))
                ? f.zone_id
                : domain::ids::ZoneId{};

        time::Timestamp ts = f.last_seen_at.nanoseconds() > 0U
                                 ? f.last_seen_at
                                 : time::Timestamp(1000ULL, time::ClockDomain::Steady);
        auto it = last_sync_ts_.find(f.firefighter_id);
        if (it != last_sync_ts_.end() && ts.nanoseconds() <= it->second.nanoseconds()) {
            continue;
        }
        last_sync_ts_[f.firefighter_id] = ts;

        FirefighterDynamicState dyn;
        dyn.firefighter_id = f.firefighter_id;
        dyn.floor_id = f.floor_id;
        dyn.zone_id = valid_zone;
        dyn.position = f.position;
        dyn.callsign = f.callsign.empty() ? ("FF-" + std::to_string(f.firefighter_id.value()))
                                          : f.callsign;
        if (dyn.callsign.size() > kMaxDynamicStringBytes) {
            dyn.callsign.resize(kMaxDynamicStringBytes);
        }
        dyn.duty_status = map_duty_status(f);
        dyn.meta.source_id = bridge_id_;
        dyn.meta.provenance = f.simulated ? ProvenanceKind::SyntheticDemo
                                        : ProvenanceKind::VerifiedFacilityMap;
        dyn.meta.epistemic =
            f.simulated ? EpistemicLabel::Simulated
                        : (f.comms.comms_status == sensors::FirefighterCommsStatus::LostSignal
                               ? EpistemicLabel::Stale
                               : EpistemicLabel::Known);
        dyn.meta.confidence = std::min(1.0, std::max(0.0, f.safety_score));
        dyn.meta.event_time = ts;
        dyn.meta.receive_time = ts;
        dyn.meta.evidence_id = snapshot.snapshot_sequence;

        const core::Status st = world_manager_.apply_firefighter_update(
            UpdateEnvelope{bridge_id_, next_seq_++}, dyn);
        if (st.ok()) {
            synced_count_.fetch_add(1U, std::memory_order_relaxed);
        } else {
            failed_count_.fetch_add(1U, std::memory_order_relaxed);
        }
    }
    return core::Status::success();
}

std::uint64_t BsmFirefighterTwinBridge::synced_count() const noexcept {
    return synced_count_.load(std::memory_order_relaxed);
}

std::uint64_t BsmFirefighterTwinBridge::skipped_count() const noexcept {
    return skipped_count_.load(std::memory_order_relaxed);
}

std::uint64_t BsmFirefighterTwinBridge::failed_count() const noexcept {
    return failed_count_.load(std::memory_order_relaxed);
}

} // namespace firevision::building_state
