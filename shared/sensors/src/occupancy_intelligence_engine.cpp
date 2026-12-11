#include "firevision/sensors/occupancy_intelligence_engine.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <tuple>
#include <utility>

namespace firevision::sensors {

namespace {

double clamp01(double v) noexcept {
    if (!std::isfinite(v)) {
        return 0.0;
    }
    return std::min(1.0, std::max(0.0, v));
}

double distance_3d(const geometry::Point3D& a, const geometry::Point3D& b) noexcept {
    const double dx = a.x - b.x;
    const double dy = a.y - b.y;
    const double dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

std::int64_t age_ms(const time::Timestamp& newer, const time::Timestamp& older) noexcept {
    if (newer.nanoseconds() <= older.nanoseconds()) {
        return 0;
    }
    return static_cast<std::int64_t>((newer.nanoseconds() - older.nanoseconds()) / 1000000ULL);
}

class FnOccupancySink final : public IOccupancyIntelligenceSink {
public:
    FnOccupancySink(std::string name,
                    std::function<core::Status(const OccupancyIntelligenceSnapshot&)> cb)
        : name_(std::move(name)), cb_(std::move(cb)) {}

    [[nodiscard]] std::string sink_name() const override { return name_; }
    [[nodiscard]] core::Status on_occupancy_updated(
        const OccupancyIntelligenceSnapshot& snapshot) override {
        if (cb_) {
            return cb_(snapshot);
        }
        return core::Status::success();
    }

private:
    std::string name_;
    std::function<core::Status(const OccupancyIntelligenceSnapshot&)> cb_;
};

} // namespace

// --- ScopedOccupancySink ---

ScopedOccupancySink::ScopedOccupancySink(OccupancyIntelligenceEngine* engine,
                                         std::uint64_t sink_id) noexcept
    : engine_(engine), id_(sink_id) {}

ScopedOccupancySink::~ScopedOccupancySink() {
    unregister();
}

ScopedOccupancySink::ScopedOccupancySink(ScopedOccupancySink&& other) noexcept
    : engine_(other.engine_), id_(other.id_) {
    other.engine_ = nullptr;
    other.id_ = 0U;
}

ScopedOccupancySink& ScopedOccupancySink::operator=(ScopedOccupancySink&& other) noexcept {
    if (this != &other) {
        unregister();
        engine_ = other.engine_;
        id_ = other.id_;
        other.engine_ = nullptr;
        other.id_ = 0U;
    }
    return *this;
}

bool ScopedOccupancySink::is_active() const noexcept {
    return engine_ != nullptr && id_ != 0U;
}

void ScopedOccupancySink::unregister() noexcept {
    if (engine_ != nullptr && id_ != 0U) {
        engine_->unregister_sink(id_);
    }
    engine_ = nullptr;
    id_ = 0U;
}

// --- OccupancyIntelligenceEngine ---

OccupancyIntelligenceEngine::OccupancyIntelligenceEngine(
    OccupancyEngineConfig config,
    std::string instance_id,
    const time::TimeProvider* time_provider)
    : config_(std::move(config)),
      instance_id_(instance_id.empty() ? "occupancy-intelligence-engine" : std::move(instance_id)),
      time_provider_(time_provider != nullptr ? time_provider : &default_time_) {}

OccupancyIntelligenceEngine::~OccupancyIntelligenceEngine() = default;

time::Timestamp OccupancyIntelligenceEngine::current_timestamp() const noexcept {
    if (time_provider_ != nullptr) {
        return time_provider_->steady_clock().now();
    }
    return time::Timestamp(1000ULL, time::ClockDomain::Steady);
}

DeliveryAck OccupancyIntelligenceEngine::on_sensor_event(const SensorEvent& event) {
    if (!event.sensor_id.is_valid()) {
        return DeliveryAck{event.event_id, instance_id_, false, "Invalid SensorId"};
    }
    if ((event.kind != SensorEventKind::SampleReceived &&
         event.kind != SensorEventKind::ThresholdAlert) ||
        !event.sample.has_value()) {
        return DeliveryAck{event.event_id, instance_id_, true, "Non-sample event acknowledged"};
    }

    const auto& s = *event.sample;
    std::uint32_t count = 0U;
    if (event.sensor_type == UniversalSensorType::Occupancy) {
        const auto v = s.integer_count > 0 ? s.integer_count
                                           : static_cast<std::int64_t>(s.calibrated_value);
        count = static_cast<std::uint32_t>(std::max<std::int64_t>(0, v));
    } else if (event.sensor_type == UniversalSensorType::Radar) {
        count = s.target_count > 0U ? s.target_count
                                    : static_cast<std::uint32_t>(std::max(0.0, s.calibrated_value));
    } else if (event.sensor_type == UniversalSensorType::Motion) {
        count = (s.binary_state || s.calibrated_value >= 0.5) ? 1U : 0U;
    } else {
        return DeliveryAck{event.event_id, instance_id_, true, "Non-occupancy modality ignored"};
    }

    if (count == 0U) {
        return DeliveryAck{event.event_id, instance_id_, true, "Zero occupancy observation"};
    }

    OccupancyObservationInput obs;
    // Key zone-sensor aggregates stably by sensor ID if no explicit track id
    obs.track_id = 5000000ULL + event.sensor_id.value();
    obs.role = TrackedPersonRole::People;
    obs.group_count = count;
    obs.label = std::string(to_string(event.sensor_type)) + "-" +
                std::to_string(event.sensor_id.value());
    obs.building_id = event.building_mapping.building_id;
    obs.floor_id = event.building_mapping.floor_id;
    obs.zone_id = event.building_mapping.zone_id;
    obs.room_id = event.building_mapping.room_id;
    obs.position = event.location.position;
    obs.confidence = s.confidence;
    obs.source_sensor_id = event.sensor_id;
    obs.observed_at = s.event_time.nanoseconds() > 0U ? s.event_time : event.event_time;
    obs.simulated = s.simulated;

    auto res = ingest_observation(obs);
    if (!res.ok()) {
        return DeliveryAck{event.event_id, instance_id_, false, res.status().message};
    }
    return DeliveryAck{event.event_id, instance_id_, true, {}};
}

void OccupancyIntelligenceEngine::add_candidate_exit(ExitTarget exit_target) {
    if (!exit_target.exit_id.is_valid()) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& ex : exits_) {
        if (ex.exit_id == exit_target.exit_id) {
            ex = std::move(exit_target);
            return;
        }
    }
    exits_.push_back(std::move(exit_target));
}

void OccupancyIntelligenceEngine::clear_candidate_exits() {
    std::lock_guard<std::mutex> lock(mutex_);
    exits_.clear();
}

std::optional<ExitTarget> OccupancyIntelligenceEngine::find_nearest_exit_locked(
    domain::ids::FloorId floor_id,
    const geometry::Point3D& pos) const noexcept {
    const ExitTarget* best_same_floor = nullptr;
    double best_same_dist = 1e12;
    const ExitTarget* best_any = nullptr;
    double best_any_dist = 1e12;

    for (const auto& ex : exits_) {
        if (!ex.passable) {
            continue;
        }
        const double d = distance_3d(pos, ex.position);
        if (ex.floor_id == floor_id && d < best_same_dist) {
            best_same_dist = d;
            best_same_floor = &ex;
        }
        if (d < best_any_dist) {
            best_any_dist = d;
            best_any = &ex;
        }
    }
    if (best_same_floor != nullptr) {
        return *best_same_floor;
    }
    if (best_any != nullptr) {
        return *best_any;
    }
    return std::nullopt;
}

void OccupancyIntelligenceEngine::refresh_predictions_and_priority_locked(
    TrackedEntityRecord& rec) const {
    rec.predicted_positions.clear();
    rec.predicted_positions.reserve(config_.prediction_horizons_s.size());

    double dist_to_dest = -1.0;
    if (rec.destination_position.has_value()) {
        dist_to_dest = distance_3d(rec.current_position, *rec.destination_position);
        if (rec.speed_m_per_s >= config_.stationary_speed_threshold_m_per_s) {
            rec.estimated_eta_s = dist_to_dest / rec.speed_m_per_s;
        } else if (!rec.evacuated && rec.movement_state != MovementState::Trapped) {
            rec.estimated_eta_s =
                dist_to_dest / baseline_evacuation_speed_m_per_s(rec.role);
        } else {
            rec.estimated_eta_s.reset();
        }
    } else {
        rec.estimated_eta_s.reset();
    }

    for (const double h_s : config_.prediction_horizons_s) {
        if (h_s <= 0.0) {
            continue;
        }
        PredictedTrajectoryPoint pt;
        pt.horizon_s = h_s;
        pt.estimated_floor_id = rec.floor_id;

        geometry::Point3D proj{
            rec.current_position.x + rec.velocity.vx_m_per_s * h_s,
            rec.current_position.y + rec.velocity.vy_m_per_s * h_s,
            rec.current_position.z + rec.velocity.vz_m_per_s * h_s,
        };
        if (rec.destination_position.has_value() && dist_to_dest >= 0.0) {
            const double travel = rec.speed_m_per_s * h_s;
            if (travel >= dist_to_dest &&
                rec.speed_m_per_s >= config_.stationary_speed_threshold_m_per_s) {
                proj = *rec.destination_position;
            }
        }
        pt.predicted_position = proj;
        pt.confidence = clamp01(rec.confidence * std::exp(-0.015 * h_s));
        pt.uncertainty_radius_m = 0.4 + 0.18 * h_s + (rec.stale ? 2.0 : 0.0);
        rec.predicted_positions.push_back(std::move(pt));
    }

    double base_prio = 0.35;
    switch (rec.role) {
        case TrackedPersonRole::Patient: base_prio = 0.90; break;
        case TrackedPersonRole::Disabled: base_prio = 0.85; break;
        case TrackedPersonRole::Child: base_prio = 0.80; break;
        case TrackedPersonRole::Visitor: base_prio = 0.50; break;
        case TrackedPersonRole::People: base_prio = 0.45; break;
        case TrackedPersonRole::Security: base_prio = 0.25; break;
        case TrackedPersonRole::Maintenance: base_prio = 0.35; break;
        case TrackedPersonRole::Firefighter: base_prio = 0.15; break;
    }
    if (rec.movement_state == MovementState::Trapped) {
        base_prio = std::max(base_prio, 0.96);
    } else if (rec.movement_state == MovementState::Stalled) {
        base_prio = std::min(1.0, base_prio + 0.15);
    } else if (rec.evacuated) {
        base_prio = 0.0;
    }
    rec.evacuation_priority_score = clamp01(base_prio);
}

core::Result<TrackedEntityRecord> OccupancyIntelligenceEngine::ingest_observation(
    const OccupancyObservationInput& obs) {
    if (!obs.floor_id.is_valid() ||
        !std::isfinite(obs.position.x) || !std::isfinite(obs.position.y) ||
        !std::isfinite(obs.position.z)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "OccupancyObservationInput requires valid FloorId and finite position");
    }

    const time::Timestamp t_start = current_timestamp();
    const time::Timestamp now =
        obs.observed_at.nanoseconds() > 0U ? obs.observed_at : t_start;

    TrackedEntityRecord out_record;
    OccupancyIntelligenceSnapshot snap;

    {
        std::lock_guard<std::mutex> lock(mutex_);

        std::uint64_t tid = obs.track_id;
        bool is_new = false;
        if (tid == 0U) {
            double best_dist = config_.association_radius_m;
            std::uint64_t best_id = 0U;
            for (const auto& kv : tracks_) {
                const auto& tr = kv.second.record;
                if (tr.evacuated || tr.floor_id != obs.floor_id || tr.role != obs.role) {
                    continue;
                }
                const double d_curr = distance_3d(tr.current_position, obs.position);
                double dt_s =
                    static_cast<double>(age_ms(now, tr.last_seen_at)) / 1000.0;
                dt_s = std::min(15.0, std::max(0.0, dt_s));
                const geometry::Point3D extrapolated{
                    tr.current_position.x + tr.velocity.vx_m_per_s * dt_s,
                    tr.current_position.y + tr.velocity.vy_m_per_s * dt_s,
                    tr.current_position.z + tr.velocity.vz_m_per_s * dt_s,
                };
                const double d_pred = distance_3d(extrapolated, obs.position);
                const double d_min = std::min(d_curr, d_pred);
                if (d_min <= best_dist) {
                    best_dist = d_min;
                    best_id = kv.first;
                }
            }
            if (best_id != 0U) {
                tid = best_id;
                tracks_associated_.fetch_add(1U, std::memory_order_relaxed);
            } else {
                tid = next_track_id_++;
                is_new = true;
            }
        }

        auto it = tracks_.find(tid);
        if (it == tracks_.end()) {
            if (tracks_.size() >= config_.max_tracks) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Occupancy track capacity reached");
            }
            is_new = true;
            InternalTrackState fresh;
            fresh.record.track_id = tid;
            fresh.record.role = obs.role;
            fresh.record.group_count = std::max(1U, obs.group_count);
            fresh.record.callsign_or_label =
                obs.label.empty()
                    ? (std::string(to_string(obs.role)) + "-" + std::to_string(tid))
                    : obs.label;
            fresh.record.building_id = obs.building_id;
            fresh.record.floor_id = obs.floor_id;
            fresh.record.zone_id = obs.zone_id;
            fresh.record.room_id = obs.room_id;
            fresh.record.current_position = obs.position;
            fresh.record.first_seen_at = now;
            fresh.record.last_seen_at = now;
            fresh.last_significant_motion_at = now;
            fresh.record.requires_assistance = is_vulnerable_role(obs.role) || obs.trapped_flag;
            if (obs.measured_velocity.has_value()) {
                fresh.record.velocity = *obs.measured_velocity;
            }
            it = tracks_.emplace(tid, std::move(fresh)).first;
            tracks_created_.fetch_add(1U, std::memory_order_relaxed);
        }

        auto& st = it->second;
        auto& rec = st.record;

        if (!is_new && now < rec.last_seen_at) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Out-of-order timestamp rejected for track");
        }

        const double dt_s =
            is_new ? 0.0 : static_cast<double>(age_ms(now, rec.last_seen_at)) / 1000.0;
        const double step_dist = is_new ? 0.0 : distance_3d(rec.current_position, obs.position);

        if (!is_new && dt_s >= 0.01) {
            Velocity3D inst{
                (obs.position.x - rec.current_position.x) / dt_s,
                (obs.position.y - rec.current_position.y) / dt_s,
                (obs.position.z - rec.current_position.z) / dt_s,
            };
            if (obs.measured_velocity.has_value()) {
                inst.vx_m_per_s = 0.5 * inst.vx_m_per_s + 0.5 * obs.measured_velocity->vx_m_per_s;
                inst.vy_m_per_s = 0.5 * inst.vy_m_per_s + 0.5 * obs.measured_velocity->vy_m_per_s;
                inst.vz_m_per_s = 0.5 * inst.vz_m_per_s + 0.5 * obs.measured_velocity->vz_m_per_s;
            }
            const double b = clamp01(config_.beta_velocity_gain);
            rec.velocity.vx_m_per_s = (1.0 - b) * rec.velocity.vx_m_per_s + b * inst.vx_m_per_s;
            rec.velocity.vy_m_per_s = (1.0 - b) * rec.velocity.vy_m_per_s + b * inst.vy_m_per_s;
            rec.velocity.vz_m_per_s = (1.0 - b) * rec.velocity.vz_m_per_s + b * inst.vz_m_per_s;

            const double spd = rec.velocity.speed_m_per_s();
            if (spd > config_.max_human_speed_m_per_s) {
                const double scale = config_.max_human_speed_m_per_s / spd;
                rec.velocity.vx_m_per_s *= scale;
                rec.velocity.vy_m_per_s *= scale;
                rec.velocity.vz_m_per_s *= scale;
            }
            const double a = clamp01(config_.alpha_position_gain);
            rec.current_position.x = (1.0 - a) * rec.current_position.x + a * obs.position.x;
            rec.current_position.y = (1.0 - a) * rec.current_position.y + a * obs.position.y;
            rec.current_position.z = (1.0 - a) * rec.current_position.z + a * obs.position.z;
            rec.distance_traveled_m += step_dist;
        } else {
            rec.current_position = obs.position;
            if (obs.measured_velocity.has_value()) {
                rec.velocity = *obs.measured_velocity;
            }
        }

        rec.role = obs.role;
        rec.group_count = std::max(1U, obs.group_count);
        if (!obs.label.empty()) {
            rec.callsign_or_label = obs.label;
        }
        if (obs.building_id.is_valid()) {
            rec.building_id = obs.building_id;
        }
        rec.floor_id = obs.floor_id;
        if (obs.zone_id.is_valid()) {
            rec.zone_id = obs.zone_id;
        }
        if (obs.room_id.is_valid()) {
            rec.room_id = obs.room_id;
        }

        rec.speed_m_per_s = rec.velocity.speed_m_per_s();
        rec.heading_deg = rec.velocity.heading_deg();
        rec.confidence = clamp01(obs.confidence);
        rec.last_seen_at = now;
        rec.last_source_sensor_id = obs.source_sensor_id;
        rec.stale = false;
        rec.simulated = obs.simulated;
        rec.requires_assistance = is_vulnerable_role(rec.role) || obs.trapped_flag;

        // Destination resolution
        if (obs.destination_room_id.is_valid()) {
            rec.destination_room_id = obs.destination_room_id;
        }
        if (obs.destination_exit_id.is_valid()) {
            rec.destination_exit_id = obs.destination_exit_id;
        }
        if (obs.destination_position.has_value()) {
            rec.destination_position = obs.destination_position;
        }
        if (!obs.destination_label.empty()) {
            rec.destination_label = obs.destination_label;
        }
        if (!rec.destination_position.has_value() && rec.role != TrackedPersonRole::Firefighter) {
            const auto nearest_ex = find_nearest_exit_locked(rec.floor_id, rec.current_position);
            if (nearest_ex.has_value()) {
                rec.destination_exit_id = nearest_ex->exit_id;
                rec.destination_position = nearest_ex->position;
                rec.destination_label =
                    nearest_ex->label.empty()
                        ? ("Exit-" + std::to_string(nearest_ex->exit_id.value()))
                        : nearest_ex->label;
            }
        }

        // Classify movement state
        if (obs.trapped_flag) {
            rec.movement_state = MovementState::Trapped;
            stalled_detected_.fetch_add(1U, std::memory_order_relaxed);
        } else if (rec.evacuated) {
            rec.movement_state = MovementState::ExitedBuilding;
        } else if (std::abs(rec.velocity.vz_m_per_s) >= 0.15) {
            rec.movement_state =
                (rec.velocity.vz_m_per_s > 0.0) ? MovementState::Ascending
                                                : MovementState::Descending;
            st.last_significant_motion_at = now;
        } else if (rec.speed_m_per_s >= config_.stationary_speed_threshold_m_per_s) {
            bool heading_to_exit = false;
            if (rec.destination_position.has_value()) {
                const double dx = rec.destination_position->x - rec.current_position.x;
                const double dy = rec.destination_position->y - rec.current_position.y;
                const double dot = dx * rec.velocity.vx_m_per_s + dy * rec.velocity.vy_m_per_s;
                heading_to_exit = (dot > 0.0);
            }
            rec.movement_state =
                (heading_to_exit && rec.role != TrackedPersonRole::Firefighter)
                    ? MovementState::Evacuating
                    : MovementState::Moving;
            st.last_significant_motion_at = now;
        } else {
            const std::int64_t idle_ms = age_ms(now, st.last_significant_motion_at);
            if (idle_ms >= config_.stall_timeout.count() &&
                rec.role != TrackedPersonRole::Firefighter) {
                rec.movement_state = MovementState::Stalled;
                stalled_detected_.fetch_add(1U, std::memory_order_relaxed);
            } else {
                rec.movement_state = MovementState::Stationary;
            }
        }

        // Record bounded history sample
        if (rec.history.size() >= config_.max_history_per_track && !rec.history.empty()) {
            rec.history.erase(rec.history.begin());
        }
        rec.history.push_back(TrackedTrajectorySample{
            now, rec.current_position, rec.velocity, rec.speed_m_per_s, rec.floor_id,
            rec.zone_id, rec.room_id, rec.confidence, rec.last_source_sensor_id,
            rec.movement_state});

        refresh_predictions_and_priority_locked(rec);
        out_record = rec;
        observations_ingested_.fetch_add(1U, std::memory_order_relaxed);
        snap = build_snapshot_locked(now);
    }

    const time::Timestamp t_end = current_timestamp();
    if (t_end.nanoseconds() >= t_start.nanoseconds()) {
        record_latency(t_end.nanoseconds() - t_start.nanoseconds());
    }
    notify_sinks(snap);
    return out_record;
}

bool OccupancyIntelligenceEngine::mark_exited(std::uint64_t track_id,
                                              const time::Timestamp& now) {
    OccupancyIntelligenceSnapshot snap;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = tracks_.find(track_id);
        if (it == tracks_.end()) {
            return false;
        }
        auto& rec = it->second.record;
        rec.evacuated = true;
        rec.movement_state = MovementState::ExitedBuilding;
        rec.velocity = Velocity3D{};
        rec.speed_m_per_s = 0.0;
        rec.last_seen_at = now;
        refresh_predictions_and_priority_locked(rec);
        snap = build_snapshot_locked(now);
    }
    notify_sinks(snap);
    return true;
}

bool OccupancyIntelligenceEngine::remove_track(std::uint64_t track_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    return tracks_.erase(track_id) > 0U;
}

std::size_t OccupancyIntelligenceEngine::prune_stale(const time::Timestamp& now) {
    std::size_t removed = 0U;
    std::lock_guard<std::mutex> lock(mutex_);
    const std::int64_t horizon_ms = std::max<std::int64_t>(1, config_.stale_horizon.count());
    for (auto it = tracks_.begin(); it != tracks_.end();) {
        if (age_ms(now, it->second.record.last_seen_at) > horizon_ms) {
            it = tracks_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    tracks_pruned_.fetch_add(removed, std::memory_order_relaxed);
    return removed;
}

OccupancyIntelligenceSnapshot OccupancyIntelligenceEngine::build_snapshot_locked(
    const time::Timestamp& now) const {
    OccupancyIntelligenceSnapshot snap;
    snap.captured_at = now;
    snap.snapshot_sequence = next_snapshot_seq_.fetch_add(1U, std::memory_order_relaxed);
    snap.tracks.reserve(tracks_.size());

    using ZoneKey = std::tuple<std::uint64_t, std::uint64_t, std::uint64_t>;
    struct ZoneAcc {
        ZoneOccupancySnapshot snap{};
        double conf_sum{0.0};
        std::size_t track_cnt{0U};
    };
    std::map<ZoneKey, ZoneAcc> zone_map;

    const double hl_ms =
        static_cast<double>(std::max<std::int64_t>(1, config_.confidence_half_life.count()));
    const std::int64_t stale_ms = std::max<std::int64_t>(1, config_.stale_horizon.count());

    for (const auto& kv : tracks_) {
        TrackedEntityRecord rec = kv.second.record;
        const std::int64_t elapsed = age_ms(now, rec.last_seen_at);
        if (elapsed > 0 && !rec.evacuated) {
            rec.confidence = clamp01(
                rec.confidence * std::exp(-0.6931471805599453 * static_cast<double>(elapsed) / hl_ms));
            rec.stale = (elapsed > stale_ms);
            refresh_predictions_and_priority_locked(rec);
        }

        if (!rec.evacuated) {
            if (rec.role == TrackedPersonRole::Firefighter) {
                snap.total_firefighters += rec.group_count;
            } else {
                snap.total_active_occupants += rec.group_count;
            }
            if (is_vulnerable_role(rec.role)) {
                snap.vulnerable_count += rec.group_count;
            }
            if (rec.movement_state == MovementState::Stalled ||
                rec.movement_state == MovementState::Trapped) {
                snap.stalled_or_trapped_count += rec.group_count;
            }

            const ZoneKey zk = std::make_tuple(rec.floor_id.value(), rec.zone_id.value(),
                                               rec.room_id.value());
            auto& za = zone_map[zk];
            za.snap.building_id = rec.building_id;
            za.snap.floor_id = rec.floor_id;
            za.snap.zone_id = rec.zone_id;
            za.snap.room_id = rec.room_id;
            if (rec.role == TrackedPersonRole::Firefighter) {
                za.snap.firefighters += rec.group_count;
            } else {
                za.snap.total_people += rec.group_count;
                switch (rec.role) {
                    case TrackedPersonRole::Visitor: za.snap.visitors += rec.group_count; break;
                    case TrackedPersonRole::Disabled: za.snap.disabled += rec.group_count; break;
                    case TrackedPersonRole::Child: za.snap.children += rec.group_count; break;
                    case TrackedPersonRole::Patient: za.snap.patients += rec.group_count; break;
                    case TrackedPersonRole::Security: za.snap.security += rec.group_count; break;
                    case TrackedPersonRole::Maintenance:
                        za.snap.maintenance += rec.group_count;
                        break;
                    case TrackedPersonRole::People:
                    case TrackedPersonRole::Firefighter:
                        break;
                }
            }
            if (rec.movement_state == MovementState::Moving ||
                rec.movement_state == MovementState::Evacuating ||
                rec.movement_state == MovementState::Ascending ||
                rec.movement_state == MovementState::Descending) {
                za.snap.moving_count += rec.group_count;
            }
            if (rec.movement_state == MovementState::Stalled ||
                rec.movement_state == MovementState::Trapped) {
                za.snap.stalled_or_trapped += rec.group_count;
            }
            za.snap.max_evacuation_priority =
                std::max(za.snap.max_evacuation_priority, rec.evacuation_priority_score);
            za.conf_sum += rec.confidence;
            ++za.track_cnt;
        }
        snap.tracks.push_back(std::move(rec));
    }

    snap.zone_summaries.reserve(zone_map.size());
    for (auto& kv : zone_map) {
        if (kv.second.track_cnt > 0U) {
            kv.second.snap.average_confidence =
                kv.second.conf_sum / static_cast<double>(kv.second.track_cnt);
        }
        snap.zone_summaries.push_back(std::move(kv.second.snap));
    }

    std::ostringstream oss;
    oss << "occupants=" << snap.total_active_occupants
        << " firefighters=" << snap.total_firefighters
        << " vulnerable=" << snap.vulnerable_count
        << " stalled=" << snap.stalled_or_trapped_count;
    snap.summary = oss.str();
    return snap;
}

OccupancyIntelligenceSnapshot OccupancyIntelligenceEngine::snapshot(
    const time::Timestamp& now) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return build_snapshot_locked(now);
}

std::optional<TrackedEntityRecord> OccupancyIntelligenceEngine::find_track(
    std::uint64_t track_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = tracks_.find(track_id);
    if (it == tracks_.end()) {
        return std::nullopt;
    }
    return it->second.record;
}

std::vector<TrackedEntityRecord> OccupancyIntelligenceEngine::query_by_role(
    TrackedPersonRole role) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<TrackedEntityRecord> out;
    for (const auto& kv : tracks_) {
        if (kv.second.record.role == role && !kv.second.record.evacuated) {
            out.push_back(kv.second.record);
        }
    }
    return out;
}

std::vector<TrackedEntityRecord> OccupancyIntelligenceEngine::query_by_zone(
    domain::ids::FloorId floor_id,
    domain::ids::ZoneId zone_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<TrackedEntityRecord> out;
    for (const auto& kv : tracks_) {
        const auto& r = kv.second.record;
        if (!r.evacuated && r.floor_id == floor_id &&
            (!zone_id.is_valid() || r.zone_id == zone_id)) {
            out.push_back(r);
        }
    }
    return out;
}

std::uint64_t OccupancyIntelligenceEngine::register_sink(IOccupancyIntelligenceSink* sink) {
    if (sink == nullptr) {
        return 0U;
    }
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, sink, nullptr, true});
    return sid;
}

ScopedOccupancySink OccupancyIntelligenceEngine::register_sink_scoped(
    IOccupancyIntelligenceSink* sink) {
    return ScopedOccupancySink(this, register_sink(sink));
}

ScopedOccupancySink OccupancyIntelligenceEngine::register_sink_fn(
    std::string name,
    std::function<core::Status(const OccupancyIntelligenceSnapshot&)> callback) {
    if (!callback) {
        return ScopedOccupancySink{};
    }
    auto owned = std::make_shared<FnOccupancySink>(std::move(name), std::move(callback));
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, nullptr, std::move(owned), true});
    return ScopedOccupancySink(this, sid);
}

void OccupancyIntelligenceEngine::unregister_sink(std::uint64_t sink_id) noexcept {
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.erase(std::remove_if(sinks_.begin(), sinks_.end(),
                                [sink_id](const SinkEntry& e) { return e.id == sink_id; }),
                 sinks_.end());
}

void OccupancyIntelligenceEngine::set_config(OccupancyEngineConfig config) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = std::move(config);
}

OccupancyEngineConfig OccupancyIntelligenceEngine::config() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
}

OccupancyEngineMetrics OccupancyIntelligenceEngine::metrics() const noexcept {
    OccupancyEngineMetrics m;
    m.observations_ingested = observations_ingested_.load(std::memory_order_relaxed);
    m.tracks_associated = tracks_associated_.load(std::memory_order_relaxed);
    m.tracks_created = tracks_created_.load(std::memory_order_relaxed);
    m.tracks_pruned = tracks_pruned_.load(std::memory_order_relaxed);
    m.stalled_detected = stalled_detected_.load(std::memory_order_relaxed);
    m.sinks_notified = sinks_notified_.load(std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        m.active_track_count = tracks_.size();
    }
    {
        std::lock_guard<std::mutex> lock(latency_mutex_);
        m.min_update_latency_ns = min_latency_ns_;
        m.max_update_latency_ns = max_latency_ns_;
        m.total_update_latency_ns = total_latency_ns_;
    }
    return m;
}

void OccupancyIntelligenceEngine::notify_sinks(
    const OccupancyIntelligenceSnapshot& snapshot) {
    std::vector<SinkEntry> snap;
    {
        std::lock_guard<std::mutex> lock(sink_mutex_);
        snap = sinks_;
    }
    for (const auto& e : snap) {
        if (!e.active) {
            continue;
        }
        IOccupancyIntelligenceSink* target =
            e.owned_sink ? e.owned_sink.get() : e.external_sink;
        if (target != nullptr) {
            (void)target->on_occupancy_updated(snapshot);
            sinks_notified_.fetch_add(1U, std::memory_order_relaxed);
        }
    }
}

void OccupancyIntelligenceEngine::record_latency(std::uint64_t ns) noexcept {
    std::lock_guard<std::mutex> lock(latency_mutex_);
    if (min_latency_ns_ == 0U || ns < min_latency_ns_) {
        min_latency_ns_ = ns;
    }
    if (ns > max_latency_ns_) {
        max_latency_ns_ = ns;
    }
    total_latency_ns_ += ns;
}

} // namespace firevision::sensors
