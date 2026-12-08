#include "firevision/building_state/world_state_manager.hpp"

#include <unistd.h>

namespace firevision::building_state {

namespace {

inline constexpr std::uint32_t kEventWorldStateUpdated = 2501U;
inline constexpr state_machine::StateId kStateActive{1U};
inline constexpr state_machine::StateId kStateDegraded{2U};

std::uint64_t fnv1a_mix(std::uint64_t hash, std::uint64_t val) noexcept {
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    for (int i = 0; i < 8; ++i) {
        const auto byte = static_cast<std::uint8_t>((val >> (i * 8)) & 0xFFU);
        hash ^= byte;
        hash *= kPrime;
    }
    return hash;
}

std::uint64_t compute_snapshot_hash(const WorldStateSnapshot& snap) noexcept {
    std::uint64_t h = 14695981039346656037ULL;
    h = fnv1a_mix(h, snap.building_id.value());
    h = fnv1a_mix(h, snap.bsm_version);
    h = fnv1a_mix(h, snap.map_revision);
    h = fnv1a_mix(h, snap.dynamic_state.version);
    h = fnv1a_mix(h, snap.environment.version);
    h = fnv1a_mix(h, static_cast<std::uint64_t>(snap.sensors.size()));
    h = fnv1a_mix(h, static_cast<std::uint64_t>(snap.environment.hazard_regions.size()));
    return h;
}

} // namespace

domain::BuildingState WorldStateSnapshot::to_domain_building_state(
    const StaticBuildingDigitalModel& static_dm) const {
    domain::BuildingState bs = static_dm.to_domain_building_state();
    bs.version = bsm_version;

    // Apply dynamic exit/stair/elevator availability & personnel from the consistent snapshot.
    for (auto& ex : bs.exits) {
        for (const auto& dyn : dynamic_state.exits) {
            if (ex.id == dyn.exit_id) {
                ex.passable = (dyn.availability == PassageStatus::Passable &&
                               dyn.meta.epistemic == EpistemicLabel::Known);
                break;
            }
        }
    }
    for (auto& st : bs.staircases) {
        for (const auto& dyn : dynamic_state.stairs) {
            if (st.id == dyn.stair_id) {
                st.passable = (dyn.accessibility == PassageStatus::Passable &&
                               dyn.meta.epistemic == EpistemicLabel::Known);
                break;
            }
        }
    }
    for (auto& el : bs.elevators) {
        for (const auto& dyn : dynamic_state.elevators) {
            if (el.id == dyn.elevator_id) {
                el.operational = (dyn.status == ElevatorDynamicStatus::Idle ||
                                  dyn.status == ElevatorDynamicStatus::Moving ||
                                  dyn.status == ElevatorDynamicStatus::FireServiceRecall) &&
                                 dyn.meta.epistemic == EpistemicLabel::Known;
                break;
            }
        }
    }

    bs.occupants.reserve(dynamic_state.occupants.size());
    for (const auto& o : dynamic_state.occupants) {
        bs.occupants.push_back(domain::Occupant{
            o.occupant_id, o.zone_id,
            domain::Coordinate3D{o.position.x, o.position.y, o.position.z},
            o.estimated_count, domain::Confidence{o.meta.confidence}});
    }

    bs.firefighters.reserve(dynamic_state.firefighters.size());
    for (const auto& f : dynamic_state.firefighters) {
        bs.firefighters.push_back(domain::Firefighter{
            f.firefighter_id, f.zone_id,
            domain::Coordinate3D{f.position.x, f.position.y, f.position.z},
            f.callsign,
            f.duty_status == FirefighterDutyStatus::Staging ||
                f.duty_status == FirefighterDutyStatus::Assigned});
    }

    bs.commanders.reserve(dynamic_state.commanders.size());
    for (const auto& c : dynamic_state.commanders) {
        bs.commanders.push_back(domain::Commander{c.commander_id, c.callsign, c.role});
    }

    bs.sensors.reserve(sensors.size());
    for (const auto& s : sensors) {
        bs.sensors.push_back(s.to_domain_sensor());
    }

    bs.hazards.reserve(environment.hazard_regions.size());
    for (const auto& h : environment.hazard_regions) {
        bs.hazards.push_back(h.to_domain_hazard());
    }

    return bs;
}

WorldStateManager::WorldStateManager(StaticBuildingDigitalModel static_model,
                                     time::Duration freshness_limit,
                                     const time::TimeProvider& time_provider,
                                     events::EventDispatcher* dispatcher)
    : static_model_(std::move(static_model)),
      time_provider_(time_provider),
      dispatcher_(dispatcher),
      dynamic_tracker_(static_model_, freshness_limit, nullptr),
      sensor_registry_(static_model_),
      env_tracker_(static_model_, freshness_limit),
      started_at_(time_provider_.steady_clock().now()),
      sm_state_(kStateActive) {}

core::Status WorldStateManager::check_and_record_dedup_locked(const UpdateEnvelope& env) {
    if (env.source_id.empty()) {
        ++updates_rejected_;
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "UpdateEnvelope source_id must be non-empty");
    }
    const DedupKey key{env.source_id, env.event_sequence};
    if (dedup_set_.count(key) != 0U) {
        ++updates_rejected_;
        return core::Status::failure(core::ErrorCode::AlreadyExists,
                                     "Duplicate (source_id, event_sequence) rejected");
    }
    return core::Status::success();
}

void WorldStateManager::commit_version_locked(const std::string& event_name,
                                              std::uint64_t /*entity_id*/) {
    ++bsm_version_;
    ++updates_processed_;
    if (dispatcher_ != nullptr) {
        events::Event ev;
        ev.type = events::EventType{kEventWorldStateUpdated, event_name};
        ev.sequence_id = bsm_version_;
        ev.timestamp = time_provider_.steady_clock().now();
        ev.source_component = "WorldStateManager";
        (void)dispatcher_->publish(ev);
    }
}

namespace {

template <typename Fn>
core::Status run_dedup_update_locked(const UpdateEnvelope& env,
                                     std::set<std::pair<std::string, std::uint64_t>>& dedup_set,
                                     std::deque<std::pair<std::string, std::uint64_t>>& dedup_queue,
                                     std::uint64_t& rejected_count,
                                     Fn&& fn) {
    if (env.source_id.empty()) {
        ++rejected_count;
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "UpdateEnvelope source_id must be non-empty");
    }

    const std::pair<std::string, std::uint64_t> key{env.source_id, env.event_sequence};
    if (dedup_set.count(key) != 0U) {
        ++rejected_count;
        return core::Status::failure(core::ErrorCode::AlreadyExists,
                                     "Duplicate (source_id, event_sequence) rejected");
    }

    const core::Status st = fn();
    if (!st.ok()) {
        ++rejected_count;
        return st;
    }

    dedup_set.insert(key);
    if (dedup_queue.size() >= kMaxWorldDedupEntries) {
        dedup_set.erase(dedup_queue.front());
        dedup_queue.pop_front();
    }
    dedup_queue.push_back(key);
    return core::Status::success();
}

} // namespace

core::Status WorldStateManager::apply_door_update(const UpdateEnvelope& env,
                                                  const DoorDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = run_dedup_update_locked(
        env, dedup_set_, dedup_queue_, updates_rejected_,
        [&]() { return dynamic_tracker_.update_door(update); });
    if (st.ok()) {
        commit_version_locked("WorldState.DoorUpdated", update.door_id.value());
    }
    return st;
}

core::Status WorldStateManager::apply_elevator_update(const UpdateEnvelope& env,
                                                      const ElevatorDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = run_dedup_update_locked(
        env, dedup_set_, dedup_queue_, updates_rejected_,
        [&]() { return dynamic_tracker_.update_elevator(update); });
    if (st.ok()) {
        commit_version_locked("WorldState.ElevatorUpdated", update.elevator_id.value());
    }
    return st;
}

core::Status WorldStateManager::apply_stair_update(const UpdateEnvelope& env,
                                                   const StairDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = run_dedup_update_locked(
        env, dedup_set_, dedup_queue_, updates_rejected_,
        [&]() { return dynamic_tracker_.update_stair(update); });
    if (st.ok()) {
        commit_version_locked("WorldState.StairUpdated", update.stair_id.value());
    }
    return st;
}

core::Status WorldStateManager::apply_exit_update(const UpdateEnvelope& env,
                                                  const ExitDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = run_dedup_update_locked(
        env, dedup_set_, dedup_queue_, updates_rejected_,
        [&]() { return dynamic_tracker_.update_exit(update); });
    if (st.ok()) {
        commit_version_locked("WorldState.ExitUpdated", update.exit_id.value());
    }
    return st;
}

core::Status WorldStateManager::apply_occupant_update(const UpdateEnvelope& env,
                                                      const OccupantDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = run_dedup_update_locked(
        env, dedup_set_, dedup_queue_, updates_rejected_,
        [&]() { return dynamic_tracker_.update_occupant(update); });
    if (st.ok()) {
        commit_version_locked("WorldState.OccupantUpdated", update.occupant_id.value());
    }
    return st;
}

core::Status WorldStateManager::apply_firefighter_update(
    const UpdateEnvelope& env,
    const FirefighterDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = run_dedup_update_locked(
        env, dedup_set_, dedup_queue_, updates_rejected_,
        [&]() { return dynamic_tracker_.update_firefighter(update); });
    if (st.ok()) {
        commit_version_locked("WorldState.FirefighterUpdated", update.firefighter_id.value());
    }
    return st;
}

core::Status WorldStateManager::apply_commander_update(const UpdateEnvelope& env,
                                                       const CommanderDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = run_dedup_update_locked(
        env, dedup_set_, dedup_queue_, updates_rejected_,
        [&]() { return dynamic_tracker_.update_commander(update); });
    if (st.ok()) {
        commit_version_locked("WorldState.CommanderUpdated", update.commander_id.value());
    }
    return st;
}

core::Status WorldStateManager::register_sensor(const UpdateEnvelope& env,
                                                const SensorRegistrationRecord& record) {
    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = run_dedup_update_locked(
        env, dedup_set_, dedup_queue_, updates_rejected_,
        [&]() { return sensor_registry_.register_sensor(record); });
    if (st.ok()) {
        commit_version_locked("WorldState.SensorRegistered", record.id.value());
    }
    return st;
}

core::Status WorldStateManager::update_sensor_health(const UpdateEnvelope& env,
                                                     domain::ids::SensorId sensor_id,
                                                     SensorHealthStatus new_health) {
    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = run_dedup_update_locked(
        env, dedup_set_, dedup_queue_, updates_rejected_,
        [&]() { return sensor_registry_.update_health(sensor_id, new_health); });
    if (st.ok()) {
        commit_version_locked("WorldState.SensorHealthUpdated", sensor_id.value());
    }
    return st;
}

core::Result<RawSensorMeasurement> WorldStateManager::ingest_sensor_measurement(
    const UpdateEnvelope& env,
    RawSensorMeasurement measurement) {
    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status dedup_st = check_and_record_dedup_locked(env);
    if (!dedup_st.ok()) {
        return dedup_st;
    }

    const auto now = time_provider_.steady_clock().now();
    auto res = sensor_registry_.ingest_measurement(std::move(measurement), now);
    if (!res.ok()) {
        ++updates_rejected_;
        return res;
    }

    const DedupKey key{env.source_id, env.event_sequence};
    dedup_set_.insert(key);
    if (dedup_queue_.size() >= kMaxWorldDedupEntries) {
        dedup_set_.erase(dedup_queue_.front());
        dedup_queue_.pop_front();
    }
    dedup_queue_.push_back(key);

    commit_version_locked("WorldState.SensorMeasurementIngested", res.value().sensor_id.value());
    return res;
}

core::Status WorldStateManager::update_zone_condition(const UpdateEnvelope& env,
                                                      EnvironmentalZoneCondition condition) {
    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status st = run_dedup_update_locked(
        env, dedup_set_, dedup_queue_, updates_rejected_,
        [&]() { return env_tracker_.update_zone_condition(std::move(condition)); });
    if (st.ok()) {
        commit_version_locked("WorldState.ZoneConditionUpdated", 0U);
    }
    return st;
}

core::Status WorldStateManager::update_hazard_region(const UpdateEnvelope& env,
                                                   HazardRegion region) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::uint64_t hid = region.id.value();
    const core::Status st = run_dedup_update_locked(
        env, dedup_set_, dedup_queue_, updates_rejected_,
        [&]() { return env_tracker_.update_hazard_region(std::move(region)); });
    if (st.ok()) {
        commit_version_locked("WorldState.HazardRegionUpdated", hid);
    }
    return st;
}

void WorldStateManager::set_degraded(bool degraded, std::string reason) {
    std::lock_guard<std::mutex> lock(mutex_);
    degraded_ = degraded;
    degraded_reason_ = std::move(reason);
    sm_state_ = degraded_ ? kStateDegraded : kStateActive;
    commit_version_locked(degraded_ ? "WorldState.Degraded" : "WorldState.Recovered", 0U);
}

core::Status WorldStateManager::restore_from_snapshot(const WorldStateSnapshot& snapshot) {
    if (snapshot.building_id != static_model_.model().identity.id) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Checkpoint BuildingId does not match static model");
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const core::Status dyn_st = dynamic_tracker_.restore_snapshot(snapshot.dynamic_state);
    if (!dyn_st.ok()) {
        return dyn_st;
    }
    const core::Status sen_st = sensor_registry_.restore_sensors(snapshot.sensors);
    if (!sen_st.ok()) {
        return sen_st;
    }
    const core::Status env_st = env_tracker_.restore_snapshot(snapshot.environment);
    if (!env_st.ok()) {
        return env_st;
    }

    bsm_version_ = snapshot.bsm_version;
    degraded_ = snapshot.degraded;
    degraded_reason_ = snapshot.degraded_reason;
    sm_state_ = degraded_ ? kStateDegraded : kStateActive;
    dedup_set_.clear();
    dedup_queue_.clear();
    return core::Status::success();
}

WorldStateSnapshot WorldStateManager::snapshot() const {
    return snapshot_at(time_provider_.steady_clock().now());
}

WorldStateSnapshot WorldStateManager::snapshot_at(const time::Timestamp& now) const {
    std::lock_guard<std::mutex> lock(mutex_);
    WorldStateSnapshot snap;
    snap.building_id = static_model_.model().identity.id;
    snap.bsm_version = bsm_version_;
    snap.map_revision = static_model_.model().identity.provenance.map_revision;
    snap.captured_at = now;
    snap.static_model = static_model_.model();
    snap.dynamic_state = dynamic_tracker_.snapshot(now);
    snap.environment = env_tracker_.snapshot(now);
    snap.sensors = sensor_registry_.list_sensors();
    snap.degraded = degraded_;
    snap.degraded_reason = degraded_reason_;
    snap.integrity_hash = compute_snapshot_hash(snap);
    return snap;
}

std::uint64_t WorldStateManager::bsm_version() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return bsm_version_;
}

state_machine::StateId WorldStateManager::lifecycle_state() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return sm_state_;
}

const StaticBuildingDigitalModel& WorldStateManager::static_digital_model() const noexcept {
    return static_model_;
}

diagnostics::ServiceStatus WorldStateManager::current_status() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return degraded_ ? diagnostics::ServiceStatus::Degraded : diagnostics::ServiceStatus::Healthy;
}

diagnostics::VersionInfo WorldStateManager::version_info() const {
    return diagnostics::VersionInfo{2U, 5U, 0U, "phase-2.5"};
}

diagnostics::HealthSnapshot WorldStateManager::health_snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return diagnostics::HealthSnapshot{
        "WorldStateManager",
        degraded_ ? diagnostics::ServiceStatus::Degraded : diagnostics::ServiceStatus::Healthy,
        static_cast<std::int64_t>(::getpid()),
        time_provider_.steady_clock().now()};
}

diagnostics::RuntimeMetrics WorldStateManager::runtime_metrics() const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto now = time_provider_.steady_clock().now();
    return diagnostics::RuntimeMetrics{
        updates_processed_,
        updates_rejected_,
        0U,
        now.elapsed_since(started_at_)};
}

diagnostics::DiagnosticRecord WorldStateManager::diagnostic_record() const {
    return diagnostics::DiagnosticRecord{health_snapshot(), version_info(), runtime_metrics()};
}

} // namespace firevision::building_state
