#include "firevision/building_state/world_state_manager.hpp"

#include "binary_codec_helpers.hpp"
#include "firevision/core/service_base.hpp"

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

WorldStateSnapshot::WorldStateSnapshot(const WorldStateSnapshot& other)
    : building_id(other.building_id),
      bsm_version(other.bsm_version),
      map_revision(other.map_revision),
      captured_at(other.captured_at),
      static_model(other.static_model),
      dynamic_state(other.dynamic_state),
      environment(other.environment),
      degraded(other.degraded),
      degraded_reason(other.degraded_reason),
      integrity_hash(other.integrity_hash),
      last_update_time(other.last_update_time) {
    detail::copy_vector_bounded(sensors, other.sensors);
    detail::copy_vector_bounded(update_time_history, other.update_time_history);
}

WorldStateSnapshot& WorldStateSnapshot::operator=(const WorldStateSnapshot& other) {
    if (this == &other) {
        return *this;
    }
    WorldStateSnapshot copy(other);
    *this = std::move(copy);
    return *this;
}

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

core::Result<time::TimeSyncMetadata> WorldStateManager::resolve_time_sync_locked(
    const UpdateEnvelope& env,
    const time::Timestamp& origin_ts,
    double confidence) const {
    if (env.time_sync.has_value()) {
        if (!env.time_sync->is_valid()) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "UpdateEnvelope TimeSyncMetadata is invalid");
        }
        if (!env.source_id.empty() && env.time_sync->source != env.source_id) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "TimeSyncMetadata source does not match UpdateEnvelope source_id");
        }
        return *env.time_sync;
    }

    const std::uint64_t seq = (env.event_sequence > 0U) ? env.event_sequence : (bsm_version_ + 1U);
    if (const auto* sync_tp = dynamic_cast<const time::SynchronizedTimeProvider*>(&time_provider_);
        sync_tp != nullptr) {
        return sync_tp->stamp_update(env.source_id, seq, origin_ts, confidence);
    }

    const time::Timestamp sys_now = time_provider_.system_clock().now();
    const time::Timestamp mono_now = time_provider_.steady_clock().now();
    time::Duration lat = time::Duration::from_nanoseconds(0);
    if (origin_ts.nanoseconds() > 0ULL && origin_ts.domain() == mono_now.domain()) {
        const auto d = mono_now.elapsed_since(origin_ts);
        if (d.nanoseconds() >= 0) {
            lat = d;
        }
    } else if (origin_ts.nanoseconds() > 0ULL && origin_ts.domain() == sys_now.domain()) {
        const auto d = sys_now.elapsed_since(origin_ts);
        if (d.nanoseconds() >= 0) {
            lat = d;
        }
    }
    const double clamped_conf =
        (confidence < 0.0) ? 0.0 : ((confidence > 1.0) ? 1.0 : confidence);

    return time::TimeSyncMetadata{
        sys_now,
        "default-host-clock",
        time::ClockKind::Real,
        mono_now,
        env.source_id,
        seq,
        lat,
        clamped_conf,
        time::ClockSyncStatus::Unsynchronized};
}

void WorldStateManager::record_time_sync_locked(const time::TimeSyncMetadata& sync) {
    last_update_time_ = sync;
    if (update_time_history_.size() >= kMaxUpdateTimeHistory) {
        update_time_history_.pop_front();
    }
    update_time_history_.push_back(sync);
}

void WorldStateManager::record_step_delta_locked(BuildingStateDelta step_delta) {
    step_delta.building_id = static_model_.model().identity.id;
    step_delta.base_version = (bsm_version_ > 0U) ? (bsm_version_ - 1U) : 0U;
    step_delta.target_version = bsm_version_;
    step_delta.map_revision = static_model_.model().identity.provenance.map_revision;
    step_delta.delta_sequence = bsm_version_;
    step_delta.created_at = last_update_time_.timestamp.nanoseconds() > 0ULL
                                ? last_update_time_.timestamp
                                : time_provider_.steady_clock().now();
    if (last_update_time_.is_valid()) {
        step_delta.has_time_sync = true;
        step_delta.time_sync = last_update_time_;
    }
    if (delta_history_.size() >= kMaxDeltaHistoryEntries) {
        delta_history_.pop_front();
    }
    delta_history_.push_back(std::move(step_delta));
}

template <typename T>
void populate_entity_delta(std::vector<EntityDelta<T>>& dst,
                           std::uint64_t entity_id,
                           const std::optional<T>& before,
                           const std::optional<T>& after,
                           DeltaStatistics& stats) {
    if (!before.has_value() && after.has_value()) {
        dst.push_back(EntityDelta<T>{DeltaOp::Insert, entity_id, std::nullopt, *after});
        ++stats.inserts;
    } else if (before.has_value() && after.has_value() && !(*before == *after)) {
        dst.push_back(EntityDelta<T>{DeltaOp::Update, entity_id, *before, *after});
        ++stats.updates;
    } else {
        ++stats.noops;
    }
}

template <typename Fn>
core::Status WorldStateManager::apply_timed_update_locked(const UpdateEnvelope& env,
                                                          const time::Timestamp& origin_ts,
                                                          double confidence,
                                                          const std::string& event_name,
                                                          std::uint64_t entity_id,
                                                          Fn&& fn) {
    const core::Status dedup_st = check_and_record_dedup_locked(env);
    if (!dedup_st.ok()) {
        return dedup_st;
    }
    const auto sync_res = resolve_time_sync_locked(env, origin_ts, confidence);
    if (!sync_res.ok()) {
        ++updates_rejected_;
        return sync_res.status();
    }
    const core::Status st = fn();
    if (!st.ok()) {
        ++updates_rejected_;
        return st;
    }

    const DedupKey key{env.source_id, env.event_sequence};
    dedup_set_.insert(key);
    if (dedup_queue_.size() >= kMaxWorldDedupEntries) {
        dedup_set_.erase(dedup_queue_.front());
        dedup_queue_.pop_front();
    }
    dedup_queue_.push_back(key);
    record_time_sync_locked(sync_res.value());
    commit_version_locked(event_name, entity_id);
    return core::Status::success();
}

core::Status WorldStateManager::apply_door_update(const UpdateEnvelope& env,
                                                  const DoorDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto before = dynamic_tracker_.find_door(update.door_id);
    const core::Status st = apply_timed_update_locked(
        env, update.meta.event_time, update.meta.confidence,
        "WorldState.DoorUpdated", update.door_id.value(),
        [&]() { return dynamic_tracker_.update_door(update); });
    if (st.ok()) {
        BuildingStateDelta sd;
        populate_entity_delta(sd.doors, update.door_id.value(), before,
                              dynamic_tracker_.find_door(update.door_id), delta_stats_);
        record_step_delta_locked(std::move(sd));
    }
    return st;
}

core::Status WorldStateManager::apply_elevator_update(const UpdateEnvelope& env,
                                                      const ElevatorDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto before = dynamic_tracker_.find_elevator(update.elevator_id);
    const core::Status st = apply_timed_update_locked(
        env, update.meta.event_time, update.meta.confidence,
        "WorldState.ElevatorUpdated", update.elevator_id.value(),
        [&]() { return dynamic_tracker_.update_elevator(update); });
    if (st.ok()) {
        BuildingStateDelta sd;
        populate_entity_delta(sd.elevators, update.elevator_id.value(), before,
                              dynamic_tracker_.find_elevator(update.elevator_id), delta_stats_);
        record_step_delta_locked(std::move(sd));
    }
    return st;
}

core::Status WorldStateManager::apply_stair_update(const UpdateEnvelope& env,
                                                   const StairDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto before = dynamic_tracker_.find_stair(update.stair_id);
    const core::Status st = apply_timed_update_locked(
        env, update.meta.event_time, update.meta.confidence,
        "WorldState.StairUpdated", update.stair_id.value(),
        [&]() { return dynamic_tracker_.update_stair(update); });
    if (st.ok()) {
        BuildingStateDelta sd;
        populate_entity_delta(sd.stairs, update.stair_id.value(), before,
                              dynamic_tracker_.find_stair(update.stair_id), delta_stats_);
        record_step_delta_locked(std::move(sd));
    }
    return st;
}

core::Status WorldStateManager::apply_exit_update(const UpdateEnvelope& env,
                                                  const ExitDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto before = dynamic_tracker_.find_exit(update.exit_id);
    const core::Status st = apply_timed_update_locked(
        env, update.meta.event_time, update.meta.confidence,
        "WorldState.ExitUpdated", update.exit_id.value(),
        [&]() { return dynamic_tracker_.update_exit(update); });
    if (st.ok()) {
        BuildingStateDelta sd;
        populate_entity_delta(sd.exits, update.exit_id.value(), before,
                              dynamic_tracker_.find_exit(update.exit_id), delta_stats_);
        record_step_delta_locked(std::move(sd));
    }
    return st;
}

core::Status WorldStateManager::apply_occupant_update(const UpdateEnvelope& env,
                                                      const OccupantDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto before = dynamic_tracker_.find_occupant(update.occupant_id);
    const core::Status st = apply_timed_update_locked(
        env, update.meta.event_time, update.meta.confidence,
        "WorldState.OccupantUpdated", update.occupant_id.value(),
        [&]() { return dynamic_tracker_.update_occupant(update); });
    if (st.ok()) {
        BuildingStateDelta sd;
        populate_entity_delta(sd.occupants, update.occupant_id.value(), before,
                              dynamic_tracker_.find_occupant(update.occupant_id), delta_stats_);
        record_step_delta_locked(std::move(sd));
    }
    return st;
}

core::Status WorldStateManager::apply_firefighter_update(
    const UpdateEnvelope& env,
    const FirefighterDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto before = dynamic_tracker_.find_firefighter(update.firefighter_id);
    const core::Status st = apply_timed_update_locked(
        env, update.meta.event_time, update.meta.confidence,
        "WorldState.FirefighterUpdated", update.firefighter_id.value(),
        [&]() { return dynamic_tracker_.update_firefighter(update); });
    if (st.ok()) {
        BuildingStateDelta sd;
        populate_entity_delta(sd.firefighters, update.firefighter_id.value(), before,
                              dynamic_tracker_.find_firefighter(update.firefighter_id),
                              delta_stats_);
        record_step_delta_locked(std::move(sd));
    }
    return st;
}

core::Status WorldStateManager::apply_commander_update(const UpdateEnvelope& env,
                                                       const CommanderDynamicState& update) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto before = dynamic_tracker_.find_commander(update.commander_id);
    const core::Status st = apply_timed_update_locked(
        env, update.meta.event_time, update.meta.confidence,
        "WorldState.CommanderUpdated", update.commander_id.value(),
        [&]() { return dynamic_tracker_.update_commander(update); });
    if (st.ok()) {
        BuildingStateDelta sd;
        populate_entity_delta(sd.commanders, update.commander_id.value(), before,
                              dynamic_tracker_.find_commander(update.commander_id), delta_stats_);
        record_step_delta_locked(std::move(sd));
    }
    return st;
}

core::Status WorldStateManager::register_sensor(const UpdateEnvelope& env,
                                                const SensorRegistrationRecord& record) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto before_res = sensor_registry_.get_sensor(record.id);
    const std::optional<SensorRegistrationRecord> before =
        before_res.ok() ? std::optional<SensorRegistrationRecord>(before_res.value())
                        : std::nullopt;
    const core::Status st = apply_timed_update_locked(
        env, record.calibration.calibrated_at, 1.0,
        "WorldState.SensorRegistered", record.id.value(),
        [&]() { return sensor_registry_.register_sensor(record); });
    if (st.ok()) {
        const auto after_res = sensor_registry_.get_sensor(record.id);
        const std::optional<SensorRegistrationRecord> after =
            after_res.ok() ? std::optional<SensorRegistrationRecord>(after_res.value())
                           : std::nullopt;
        BuildingStateDelta sd;
        populate_entity_delta(sd.sensors, record.id.value(), before, after, delta_stats_);
        record_step_delta_locked(std::move(sd));
    }
    return st;
}

core::Status WorldStateManager::update_sensor_health(const UpdateEnvelope& env,
                                                     domain::ids::SensorId sensor_id,
                                                     SensorHealthStatus new_health) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto before_res = sensor_registry_.get_sensor(sensor_id);
    const std::optional<SensorRegistrationRecord> before =
        before_res.ok() ? std::optional<SensorRegistrationRecord>(before_res.value())
                        : std::nullopt;
    const core::Status st = apply_timed_update_locked(
        env, time::Timestamp{}, 1.0,
        "WorldState.SensorHealthUpdated", sensor_id.value(),
        [&]() { return sensor_registry_.update_health(sensor_id, new_health); });
    if (st.ok()) {
        const auto after_res = sensor_registry_.get_sensor(sensor_id);
        const std::optional<SensorRegistrationRecord> after =
            after_res.ok() ? std::optional<SensorRegistrationRecord>(after_res.value())
                           : std::nullopt;
        BuildingStateDelta sd;
        populate_entity_delta(sd.sensors, sensor_id.value(), before, after, delta_stats_);
        record_step_delta_locked(std::move(sd));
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
    const auto sync_res = resolve_time_sync_locked(
        env, measurement.event_time, measurement.confidence);
    if (!sync_res.ok()) {
        ++updates_rejected_;
        return sync_res.status();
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

    record_time_sync_locked(sync_res.value());
    commit_version_locked("WorldState.SensorMeasurementIngested", res.value().sensor_id.value());
    BuildingStateDelta noop_step;
    ++delta_stats_.noops;
    record_step_delta_locked(std::move(noop_step));
    return res;
}

core::Status WorldStateManager::update_zone_condition(const UpdateEnvelope& env,
                                                      EnvironmentalZoneCondition condition) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto zid = condition.zone_id;
    const auto before = env_tracker_.find_zone_condition(zid);
    const time::Timestamp ts = condition.meta.event_time;
    const double conf = condition.meta.confidence;
    const core::Status st = apply_timed_update_locked(
        env, ts, conf, "WorldState.ZoneConditionUpdated", 0U,
        [&]() { return env_tracker_.update_zone_condition(std::move(condition)); });
    if (st.ok()) {
        BuildingStateDelta sd;
        populate_entity_delta(sd.zone_conditions, zid.value(), before,
                              env_tracker_.find_zone_condition(zid), delta_stats_);
        record_step_delta_locked(std::move(sd));
    }
    return st;
}

core::Status WorldStateManager::update_hazard_region(const UpdateEnvelope& env,
                                                   HazardRegion region) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto hid_obj = region.id;
    const std::uint64_t hid = hid_obj.value();
    const auto before = env_tracker_.find_hazard(hid_obj);
    const time::Timestamp ts = region.meta.event_time;
    const double conf = region.meta.confidence;
    const core::Status st = apply_timed_update_locked(
        env, ts, conf, "WorldState.HazardRegionUpdated", hid,
        [&]() { return env_tracker_.update_hazard_region(std::move(region)); });
    if (st.ok()) {
        BuildingStateDelta sd;
        populate_entity_delta(sd.hazard_regions, hid, before,
                              env_tracker_.find_hazard(hid_obj), delta_stats_);
        record_step_delta_locked(std::move(sd));
    }
    return st;
}

void WorldStateManager::set_degraded(bool degraded, std::string reason) {
    std::lock_guard<std::mutex> lock(mutex_);
    const bool prev_deg = degraded_;
    const std::string prev_reason = degraded_reason_;
    degraded_ = degraded;
    degraded_reason_ = std::move(reason);
    sm_state_ = degraded_ ? kStateDegraded : kStateActive;
    commit_version_locked(degraded_ ? "WorldState.Degraded" : "WorldState.Recovered", 0U);
    BuildingStateDelta sd;
    if (prev_deg != degraded_ || prev_reason != degraded_reason_) {
        sd.degraded_changed = true;
        sd.degraded_before = prev_deg;
        sd.degraded_after = degraded_;
        sd.degraded_reason_before = prev_reason;
        sd.degraded_reason_after = degraded_reason_;
    }
    record_step_delta_locked(std::move(sd));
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
    last_update_time_ = snapshot.last_update_time;
    update_time_history_.assign(snapshot.update_time_history.begin(),
                                snapshot.update_time_history.end());
    delta_history_.clear();
    return core::Status::success();
}

WorldStateSnapshot WorldStateManager::snapshot_locked(const time::Timestamp& now) const {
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
    snap.last_update_time = last_update_time_;
    snap.update_time_history.assign(update_time_history_.begin(), update_time_history_.end());
    return snap;
}

WorldStateSnapshot WorldStateManager::snapshot() const {
    return snapshot_at(time_provider_.steady_clock().now());
}

WorldStateSnapshot WorldStateManager::snapshot_at(const time::Timestamp& now) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snapshot_locked(now);
}

BuildingStateDelta WorldStateManager::capture_delta_since(
    const WorldStateSnapshot& baseline,
    DeltaStatistics* out_stats) const {
    const WorldStateSnapshot current = snapshot();
    const DeltaEncoder encoder;
    return encoder.compute_delta(baseline, current, out_stats);
}

core::Result<BuildingStateDelta> WorldStateManager::delta_snapshot(
    std::uint64_t since_bsm_version,
    DeltaStatistics* out_stats) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (since_bsm_version == bsm_version_) {
        BuildingStateDelta noop;
        noop.building_id = static_model_.model().identity.id;
        noop.base_version = bsm_version_;
        noop.target_version = bsm_version_;
        noop.map_revision = static_model_.model().identity.provenance.map_revision;
        noop.delta_sequence = bsm_version_;
        noop.created_at = time_provider_.steady_clock().now();
        if (out_stats != nullptr) {
            *out_stats = DeltaStatistics{};
        }
        return noop;
    }
    if (delta_history_.empty() ||
        since_bsm_version < delta_history_.front().base_version ||
        since_bsm_version > bsm_version_) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "Requested since_bsm_version outside delta history window");
    }

    std::size_t start_idx = delta_history_.size();
    for (std::size_t i = 0U; i < delta_history_.size(); ++i) {
        if (delta_history_[i].base_version == since_bsm_version) {
            start_idx = i;
            break;
        }
    }
    if (start_idx == delta_history_.size()) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "Non-contiguous delta history version");
    }

    BuildingStateDelta acc = delta_history_[start_idx];
    const DeltaEncoder encoder;
    for (std::size_t i = start_idx + 1U; i < delta_history_.size(); ++i) {
        auto merged = encoder.compose(acc, delta_history_[i], out_stats);
        if (!merged.ok()) {
            return merged.status();
        }
        acc = std::move(merged.value());
    }
    if (out_stats != nullptr && delta_history_.size() - start_idx == 1U) {
        DeltaStatistics s;
        s.inserts = 0U;
        s.updates = 0U;
        s.deletes = 0U;
        auto tally = [&](const auto& vec) {
            for (const auto& e : vec) {
                if (e.op == DeltaOp::Insert) ++s.inserts;
                else if (e.op == DeltaOp::Update) ++s.updates;
                else if (e.op == DeltaOp::Delete) ++s.deletes;
            }
        };
        tally(acc.doors);
        tally(acc.elevators);
        tally(acc.stairs);
        tally(acc.exits);
        tally(acc.occupants);
        tally(acc.firefighters);
        tally(acc.commanders);
        tally(acc.sensors);
        tally(acc.zone_conditions);
        tally(acc.hazard_regions);
        *out_stats = s;
    }
    return acc;
}

core::Status WorldStateManager::apply_delta(const BuildingStateDelta& delta,
                                            ConflictResolutionPolicy policy,
                                            DeltaMergeResult* out_details) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto now = time_provider_.steady_clock().now();
    const WorldStateSnapshot current = snapshot_locked(now);

    DeltaMergeResult local;
    const DeltaMerger merger;
    const auto res = merger.apply(current, delta, policy, &local);
    delta_stats_.conflicts += local.statistics.conflicts;
    delta_stats_.rollbacks += local.statistics.rollbacks;
    if (!res.ok()) {
        ++updates_rejected_;
        if (out_details != nullptr) {
            *out_details = local;
        }
        return res.status();
    }

    const WorldStateSnapshot& next = res.value();
    const core::Status dyn_st = dynamic_tracker_.restore_snapshot(next.dynamic_state);
    const core::Status sen_st = dyn_st.ok() ? sensor_registry_.restore_sensors(next.sensors) : dyn_st;
    const core::Status env_st = sen_st.ok() ? env_tracker_.restore_snapshot(next.environment) : sen_st;
    if (!env_st.ok()) {
        (void)dynamic_tracker_.restore_snapshot(current.dynamic_state);
        (void)sensor_registry_.restore_sensors(current.sensors);
        (void)env_tracker_.restore_snapshot(current.environment);
        ++updates_rejected_;
        ++delta_stats_.rollbacks;
        local.rolled_back = true;
        if (out_details != nullptr) {
            *out_details = local;
        }
        return env_st;
    }

    bsm_version_ = next.bsm_version;
    degraded_ = next.degraded;
    degraded_reason_ = next.degraded_reason;
    sm_state_ = degraded_ ? kStateDegraded : kStateActive;
    ++updates_processed_;
    delta_stats_.inserts += local.statistics.inserts;
    delta_stats_.updates += local.statistics.updates;
    delta_stats_.deletes += local.statistics.deletes;
    delta_stats_.noops += local.statistics.noops;
    if (delta.has_time_sync && delta.time_sync.is_valid()) {
        record_time_sync_locked(delta.time_sync);
    }
    if (delta_history_.size() >= kMaxDeltaHistoryEntries) {
        delta_history_.pop_front();
    }
    delta_history_.push_back(delta);

    if (dispatcher_ != nullptr) {
        events::Event ev;
        ev.type = events::EventType{kEventWorldStateUpdated, "WorldState.DeltaApplied"};
        ev.sequence_id = bsm_version_;
        ev.timestamp = now;
        ev.source_component = "WorldStateManager";
        (void)dispatcher_->publish(ev);
    }
    if (out_details != nullptr) {
        *out_details = local;
    }
    return core::Status::success();
}

core::Status WorldStateManager::rollback_delta(const BuildingStateDelta& delta,
                                               DeltaMergeResult* out_details) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto now = time_provider_.steady_clock().now();
    const WorldStateSnapshot current = snapshot_locked(now);

    DeltaMergeResult local;
    const DeltaMerger merger;
    const auto res = merger.rollback(current, delta, &local);
    if (!res.ok()) {
        if (out_details != nullptr) {
            *out_details = local;
        }
        return res.status();
    }

    const WorldStateSnapshot& prev = res.value();
    const core::Status dyn_st = dynamic_tracker_.restore_snapshot(prev.dynamic_state);
    const core::Status sen_st = dyn_st.ok() ? sensor_registry_.restore_sensors(prev.sensors) : dyn_st;
    const core::Status env_st = sen_st.ok() ? env_tracker_.restore_snapshot(prev.environment) : sen_st;
    if (!env_st.ok()) {
        (void)dynamic_tracker_.restore_snapshot(current.dynamic_state);
        (void)sensor_registry_.restore_sensors(current.sensors);
        (void)env_tracker_.restore_snapshot(current.environment);
        return env_st;
    }

    bsm_version_ = prev.bsm_version;
    degraded_ = prev.degraded;
    degraded_reason_ = prev.degraded_reason;
    sm_state_ = degraded_ ? kStateDegraded : kStateActive;
    ++delta_stats_.rollbacks;
    if (!delta_history_.empty() && delta_history_.back().target_version == delta.target_version) {
        delta_history_.pop_back();
    }
    if (dispatcher_ != nullptr) {
        events::Event ev;
        ev.type = events::EventType{kEventWorldStateUpdated, "WorldState.DeltaRolledBack"};
        ev.sequence_id = bsm_version_;
        ev.timestamp = now;
        ev.source_component = "WorldStateManager";
        (void)dispatcher_->publish(ev);
    }
    if (out_details != nullptr) {
        *out_details = local;
    }
    return core::Status::success();
}

DeltaStatistics WorldStateManager::delta_statistics() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return delta_stats_;
}

time::TimeSyncMetadata WorldStateManager::last_update_time() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return last_update_time_;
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
        core::current_process_id(),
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
