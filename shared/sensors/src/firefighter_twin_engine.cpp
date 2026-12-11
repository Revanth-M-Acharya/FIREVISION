#include "firevision/sensors/firefighter_twin_engine.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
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

class FnFirefighterTwinSink final : public IFirefighterTwinSink {
public:
    FnFirefighterTwinSink(std::string name,
                          std::function<core::Status(const SquadDigitalTwinSnapshot&)> cb)
        : name_(std::move(name)), cb_(std::move(cb)) {}

    [[nodiscard]] std::string sink_name() const override { return name_; }
    [[nodiscard]] core::Status on_firefighter_twin_updated(
        const SquadDigitalTwinSnapshot& snapshot) override {
        if (cb_) {
            return cb_(snapshot);
        }
        return core::Status::success();
    }

private:
    std::string name_;
    std::function<core::Status(const SquadDigitalTwinSnapshot&)> cb_;
};

bool is_interior_status(FirefighterMissionStatus s) noexcept {
    return s == FirefighterMissionStatus::InteriorAttack ||
           s == FirefighterMissionStatus::SearchAndRescue ||
           s == FirefighterMissionStatus::Ventilation ||
           s == FirefighterMissionStatus::Extraction ||
           s == FirefighterMissionStatus::EmergencyMayday;
}

} // namespace

// --- ScopedFirefighterTwinSink ---

ScopedFirefighterTwinSink::ScopedFirefighterTwinSink(FirefighterDigitalTwinEngine* engine,
                                                     std::uint64_t sink_id) noexcept
    : engine_(engine), id_(sink_id) {}

ScopedFirefighterTwinSink::~ScopedFirefighterTwinSink() {
    unregister();
}

ScopedFirefighterTwinSink::ScopedFirefighterTwinSink(
    ScopedFirefighterTwinSink&& other) noexcept
    : engine_(other.engine_), id_(other.id_) {
    other.engine_ = nullptr;
    other.id_ = 0U;
}

ScopedFirefighterTwinSink& ScopedFirefighterTwinSink::operator=(
    ScopedFirefighterTwinSink&& other) noexcept {
    if (this != &other) {
        unregister();
        engine_ = other.engine_;
        id_ = other.id_;
        other.engine_ = nullptr;
        other.id_ = 0U;
    }
    return *this;
}

bool ScopedFirefighterTwinSink::is_active() const noexcept {
    return engine_ != nullptr && id_ != 0U;
}

void ScopedFirefighterTwinSink::unregister() noexcept {
    if (engine_ != nullptr && id_ != 0U) {
        engine_->unregister_sink(id_);
    }
    engine_ = nullptr;
    id_ = 0U;
}

// --- FirefighterDigitalTwinEngine ---

FirefighterDigitalTwinEngine::FirefighterDigitalTwinEngine(
    FirefighterTwinConfig config,
    std::string instance_id,
    const time::TimeProvider* time_provider)
    : config_(std::move(config)),
      instance_id_(instance_id.empty() ? "firefighter-digital-twin" : std::move(instance_id)),
      time_provider_(time_provider != nullptr ? time_provider : &default_time_) {}

FirefighterDigitalTwinEngine::~FirefighterDigitalTwinEngine() = default;

time::Timestamp FirefighterDigitalTwinEngine::current_timestamp() const noexcept {
    if (time_provider_ != nullptr) {
        return time_provider_->steady_clock().now();
    }
    return time::Timestamp(1000ULL, time::ClockDomain::Steady);
}

core::Status FirefighterDigitalTwinEngine::on_hazard_updated(
    const BuildingHazardSnapshot& snapshot) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (snapshot.building_id.is_valid()) {
        building_id_ = snapshot.building_id;
    }
    for (const auto& r : snapshot.room_assessments) {
        // Recover thermal intensity conservatively in Kelvin & kW/m2
        const double est_temp = 293.15 + r.heat_score * 380.0;
        const double est_flux = r.heat_score * 20.0;
        room_env_[r.room_id] = RoomEnvState{est_temp, est_flux};
    }
    return core::Status::success();
}

core::Status FirefighterDigitalTwinEngine::on_occupancy_updated(
    const OccupancyIntelligenceSnapshot& snapshot) {
    SquadDigitalTwinSnapshot updated_snap;
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& t : snapshot.tracks) {
            if (t.role != TrackedPersonRole::Firefighter) {
                continue;
            }
            const domain::ids::FirefighterId fid(t.track_id);
            auto it = firefighters_.find(fid);
            if (it == firefighters_.end()) {
                continue;
            }
            it->second.position = t.current_position;
            it->second.floor_id = t.floor_id;
            it->second.zone_id = t.zone_id;
            it->second.room_id = t.room_id;
            it->second.velocity = t.velocity;
            it->second.speed_m_per_s = t.speed_m_per_s;
            it->second.heading_deg = t.heading_deg;
            changed = true;
        }
        if (changed) {
            updated_snap = build_snapshot_locked(snapshot.captured_at);
        }
    }
    if (changed) {
        notify_sinks(updated_snap);
    }
    return core::Status::success();
}

void FirefighterDigitalTwinEngine::add_candidate_exit(ExitTarget exit_target) {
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

std::optional<double> FirefighterDigitalTwinEngine::compute_exit_eta_locked(
    domain::ids::FloorId floor_id,
    const geometry::Point3D& pos,
    double speed) const noexcept {
    const ExitTarget* best = nullptr;
    double best_dist = 1e12;
    for (const auto& ex : exits_) {
        if (!ex.passable) {
            continue;
        }
        double d = distance_3d(pos, ex.position);
        if (ex.floor_id != floor_id) {
            d += 8.0; // vertical stair traverse penalty
        }
        if (d < best_dist) {
            best_dist = d;
            best = &ex;
        }
    }
    if (best == nullptr) {
        return std::nullopt;
    }
    const double eff_spd = std::max(0.85, speed);
    return best_dist / eff_spd;
}

void FirefighterDigitalTwinEngine::evaluate_safety_locked(
    FirefighterDigitalTwinState& st,
    const time::Timestamp& now) {
    st.alerts.clear();

    // Biometric fatigue & strain
    const double hr_norm =
        clamp01((st.heart_rate_bpm - 90.0) /
                std::max(20.0, config_.critical_heart_rate_bpm - 90.0));
    const double core_norm = clamp01((st.thermal.core_body_temp_c - 37.2) / 2.2);
    st.biometric_fatigue_score = clamp01(0.55 * hr_norm + 0.45 * core_norm);

    // SCBA consumption & remaining duration
    if (st.air_tank.max_pressure_bar <= 0.0) {
        st.air_tank.max_pressure_bar = 300.0;
    }
    st.air_tank.remaining_percent =
        std::min(100.0, std::max(0.0, (st.air_tank.pressure_bar / st.air_tank.max_pressure_bar) * 100.0));
    const double total_air_l = st.air_tank.cylinder_volume_l * std::max(0.0, st.air_tank.pressure_bar);
    const double cons = std::max(25.0, st.air_tank.consumption_l_per_min);
    st.air_tank.estimated_minutes_remaining = total_air_l / cons;
    st.air_tank.low_air_alarm =
        (st.air_tank.remaining_percent <= config_.low_air_percent_threshold) ||
        (st.air_tank.estimated_minutes_remaining <= config_.low_air_minutes_threshold);
    st.air_tank.vibralert_critical =
        (st.air_tank.remaining_percent <= config_.critical_air_percent_threshold) ||
        (st.air_tank.estimated_minutes_remaining <= 3.5);

    // Thermal exposure zone & safe work remaining
    if (st.thermal.suit_outer_temp_k >= config_.critical_suit_temp_threshold_k ||
        st.thermal.heat_flux_kw_m2 >= 15.0) {
        st.thermal.exposure_zone = ThermalExposureZone::FlashoverCritical;
        st.thermal.safe_work_minutes_remaining = 0.5;
    } else if (st.thermal.suit_outer_temp_k >= config_.burnout_suit_temp_threshold_k ||
               st.thermal.heat_flux_kw_m2 >= 7.0) {
        st.thermal.exposure_zone = ThermalExposureZone::TurnoutLimitWarning;
        st.thermal.safe_work_minutes_remaining = 4.0;
    } else if (st.thermal.suit_outer_temp_k >= 355.0) {
        st.thermal.exposure_zone = ThermalExposureZone::ElevatedGearLoad;
        st.thermal.safe_work_minutes_remaining = 12.0;
    } else if (st.thermal.suit_outer_temp_k >= 315.0) {
        st.thermal.exposure_zone = ThermalExposureZone::Warm;
        st.thermal.safe_work_minutes_remaining = 25.0;
    } else {
        st.thermal.exposure_zone = ThermalExposureZone::Ambient;
        st.thermal.safe_work_minutes_remaining = 45.0;
    }

    // Comms watchdog status
    st.comms.telemetry_age_ms = age_ms(now, st.comms.last_heartbeat_at);
    if (st.comms.mayday_active) {
        st.comms.comms_status = FirefighterCommsStatus::Mayday;
    } else if (!st.comms.radio_connected ||
               st.comms.telemetry_age_ms >= config_.comms_lost_timeout.count()) {
        st.comms.comms_status = FirefighterCommsStatus::LostSignal;
    } else if (st.comms.packet_loss_rate >= 0.25 ||
               st.comms.signal_strength_dbm <= -95.0 ||
               st.comms.telemetry_age_ms >= config_.comms_degraded_timeout.count()) {
        st.comms.comms_status = FirefighterCommsStatus::Degraded;
    } else {
        st.comms.comms_status = FirefighterCommsStatus::Online;
    }

    // PASS alarm & health state derivation
    if (st.equipment.pass_device_armed &&
        st.stationary_duration_s >= config_.pass_inactivity_seconds &&
        is_interior_status(st.mission.status)) {
        if (!st.equipment.pass_alarm_active) {
            pass_alarms_triggered_.fetch_add(1U, std::memory_order_relaxed);
        }
        st.equipment.pass_alarm_active = true;
    }

    if (st.equipment.pass_alarm_active) {
        st.health = FirefighterBiometricHealth::PassAlarmTriggered;
    } else if (st.comms.mayday_active ||
               st.heart_rate_bpm >= config_.critical_heart_rate_bpm ||
               st.thermal.core_body_temp_c >= config_.critical_core_temp_c ||
               st.air_tank.vibralert_critical ||
               st.equipment.ppe_integrity_percent < 40.0) {
        st.health = FirefighterBiometricHealth::CriticalIncapacitated;
    } else if (st.heart_rate_bpm >= config_.max_normal_heart_rate_bpm + 10.0) {
        st.health = FirefighterBiometricHealth::MedicalAlert;
    } else if (st.thermal.exposure_zone >= ThermalExposureZone::TurnoutLimitWarning ||
               st.thermal.core_body_temp_c >= 38.3) {
        st.health = FirefighterBiometricHealth::HeatStressWarning;
    } else if (st.heart_rate_bpm >= 140.0) {
        st.health = FirefighterBiometricHealth::ElevatedStrain;
    } else {
        st.health = FirefighterBiometricHealth::Nominal;
    }

    // Recall & RIT rescue decision
    st.recall_recommended =
        st.air_tank.low_air_alarm ||
        st.thermal.exposure_zone >= ThermalExposureZone::TurnoutLimitWarning ||
        st.health >= FirefighterBiometricHealth::HeatStressWarning ||
        !st.equipment.scba_unit_ok ||
        !st.equipment.radio_transceiver_ok;

    st.needs_rescue_rit =
        st.comms.mayday_active ||
        st.equipment.pass_alarm_active ||
        st.air_tank.vibralert_critical ||
        st.thermal.exposure_zone == ThermalExposureZone::FlashoverCritical ||
        st.health == FirefighterBiometricHealth::CriticalIncapacitated ||
        (st.comms.comms_status == FirefighterCommsStatus::LostSignal &&
         is_interior_status(st.mission.status));

    // Populate human-readable alerts
    if (st.comms.mayday_active) {
        st.alerts.push_back("MAYDAY_ACTIVE");
    }
    if (st.equipment.pass_alarm_active) {
        st.alerts.push_back("PASS_MOTIONLESS_ALARM");
    }
    if (st.air_tank.vibralert_critical) {
        st.alerts.push_back("SCBA_CRITICAL_AIR");
    } else if (st.air_tank.low_air_alarm) {
        st.alerts.push_back("SCBA_LOW_AIR_RECALL");
    }
    if (st.thermal.exposure_zone >= ThermalExposureZone::TurnoutLimitWarning) {
        st.alerts.push_back("THERMAL_PPE_OVEREXPOSURE");
    }
    if (st.comms.comms_status == FirefighterCommsStatus::LostSignal) {
        st.alerts.push_back("COMMS_LOST_SIGNAL");
        comms_dropouts_detected_.fetch_add(1U, std::memory_order_relaxed);
    }
    if (st.heart_rate_bpm >= config_.critical_heart_rate_bpm ||
        st.thermal.core_body_temp_c >= config_.critical_core_temp_c) {
        st.alerts.push_back("MEDICAL_HEAT_CARDIAC_STRAIN");
    }

    // Overall Firefighter Safety Score [0, 1]
    const double air_pen = clamp01(1.0 - (st.air_tank.remaining_percent / 35.0));
    const double therm_pen =
        clamp01((st.thermal.suit_outer_temp_k - 320.0) /
                std::max(50.0, config_.critical_suit_temp_threshold_k - 320.0));
    const double pass_pen = st.equipment.pass_alarm_active ? 0.90 : 0.0;
    const double mayday_pen = st.comms.mayday_active ? 0.95 : 0.0;
    const double comms_pen =
        (st.comms.comms_status == FirefighterCommsStatus::LostSignal) ? 0.55 : 0.0;
    const double peak_pen =
        std::max({air_pen, therm_pen, st.biometric_fatigue_score, pass_pen, mayday_pen, comms_pen});
    st.safety_score = clamp01(1.0 - peak_pen);
}

core::Result<FirefighterDigitalTwinState> FirefighterDigitalTwinEngine::ingest_telemetry(
    const FirefighterTelemetryInput& input) {
    if (!input.firefighter_id.is_valid() || !input.floor_id.is_valid() ||
        !std::isfinite(input.position.x) || !std::isfinite(input.position.y) ||
        !std::isfinite(input.position.z)) {
        return core::Status::failure(
            core::ErrorCode::InvalidArgument,
            "FirefighterTelemetryInput requires valid FirefighterId, FloorId, and finite position");
    }

    const time::Timestamp t0 = current_timestamp();
    const time::Timestamp now =
        input.observed_at.nanoseconds() > 0U ? input.observed_at : t0;

    FirefighterDigitalTwinState out_state;
    SquadDigitalTwinSnapshot squad_snap;
    std::size_t alerts_cnt = 0U;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (input.building_id.is_valid()) {
            building_id_ = input.building_id;
        }

        auto it = firefighters_.find(input.firefighter_id);
        const bool is_new = (it == firefighters_.end());
        if (is_new) {
            if (firefighters_.size() >= config_.max_firefighters) {
                return core::Status::failure(core::ErrorCode::InvalidArgument,
                                             "Firefighter digital twin capacity reached");
            }
            FirefighterDigitalTwinState fresh;
            fresh.firefighter_id = input.firefighter_id;
            fresh.callsign =
                input.callsign.empty() ? ("FF-" + std::to_string(input.firefighter_id.value()))
                                       : input.callsign;
            fresh.squad_id = input.squad_id.empty() ? "Squad-1" : input.squad_id;
            fresh.first_seen_at = now;
            fresh.last_seen_at = now;
            fresh.position = input.position;
            fresh.comms.last_heartbeat_at = now;
            fresh.comms.last_ack_at = now;
            it = firefighters_.emplace(input.firefighter_id, std::move(fresh)).first;
        }

        auto& st = it->second;
        if (!is_new && now < st.last_seen_at) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Out-of-order telemetry timestamp rejected");
        }

        const double dt_s =
            is_new ? 0.0 : static_cast<double>(age_ms(now, st.last_seen_at)) / 1000.0;
        const double step_dist = is_new ? 0.0 : distance_3d(st.position, input.position);

        if (!is_new && dt_s >= 0.01) {
            st.velocity = Velocity3D{
                (input.position.x - st.position.x) / dt_s,
                (input.position.y - st.position.y) / dt_s,
                (input.position.z - st.position.z) / dt_s,
            };
            st.speed_m_per_s = st.velocity.speed_m_per_s();
            st.heading_deg = st.velocity.heading_deg();
            st.distance_traveled_m += step_dist;
            if (!input.imu_motion_detected && step_dist < 0.15) {
                st.stationary_duration_s += dt_s;
                st.movement_state = MovementState::Stationary;
            } else if (std::abs(st.velocity.vz_m_per_s) >= 0.15) {
                st.stationary_duration_s = 0.0;
                st.movement_state =
                    (st.velocity.vz_m_per_s > 0.0) ? MovementState::Ascending
                                                   : MovementState::Descending;
                st.equipment.pass_alarm_active = false;
            } else if (st.speed_m_per_s >= 0.15) {
                st.stationary_duration_s = 0.0;
                st.movement_state =
                    (st.mission.status == FirefighterMissionStatus::Exiting)
                        ? MovementState::Evacuating
                        : MovementState::Moving;
                st.equipment.pass_alarm_active = false;
            } else {
                st.stationary_duration_s += dt_s;
                st.movement_state = MovementState::Stationary;
            }
        } else {
            st.movement_state =
                input.imu_motion_detected ? MovementState::Moving : MovementState::Stationary;
        }

        if (!input.callsign.empty()) {
            st.callsign = input.callsign;
        }
        if (!input.squad_id.empty()) {
            st.squad_id = input.squad_id;
        }
        if (input.building_id.is_valid()) {
            st.building_id = input.building_id;
        }
        st.floor_id = input.floor_id;
        st.zone_id = input.zone_id;
        st.room_id = input.room_id;
        st.position = input.position;
        st.simulated = input.simulated;
        st.last_seen_at = now;

        // Heart rate & respiration
        st.heart_rate_bpm = clamp01(input.heart_rate_bpm / 240.0) * 240.0;
        st.peak_heart_rate_bpm = std::max(st.peak_heart_rate_bpm, st.heart_rate_bpm);
        st.respiratory_rate_rpm = std::max(6.0, input.respiratory_rate_rpm);

        // Air tank
        st.air_tank.cylinder_volume_l = std::max(2.0, input.cylinder_volume_l);
        st.air_tank.pressure_bar = std::max(0.0, input.air_tank_pressure_bar);
        st.air_tank.consumption_l_per_min =
            (input.air_consumption_l_per_min > 0.0)
                ? input.air_consumption_l_per_min
                : (38.0 + 0.45 * std::max(0.0, st.heart_rate_bpm - 85.0));

        // Equipment loadout
        if (input.equipment.has_value()) {
            const bool prev_pass = st.equipment.pass_alarm_active;
            st.equipment = *input.equipment;
            if (prev_pass && !input.imu_motion_detected) {
                st.equipment.pass_alarm_active = true;
            }
        }

        // Thermal state merged with room environment when available
        double env_temp = input.ambient_temperature_k.value_or(293.15);
        double env_flux = input.heat_flux_kw_m2;
        if (st.room_id.is_valid() && room_env_.count(st.room_id) > 0U) {
            const auto& re = room_env_[st.room_id];
            env_temp = std::max(env_temp, re.temperature_k);
            env_flux = std::max(env_flux, re.heat_flux_kw_m2);
        }
        st.thermal.ambient_temperature_k = env_temp;
        st.thermal.suit_outer_temp_k = std::max(input.suit_outer_temp_k, env_temp * 0.92);
        st.thermal.core_body_temp_c = std::max(34.0, input.core_body_temp_c);
        st.thermal.heat_flux_kw_m2 = env_flux;
        if (dt_s > 0.0) {
            st.thermal.cumulative_heat_dose_kj_m2 += env_flux * dt_s;
        }

        // Communication
        st.comms.radio_connected = input.radio_connected;
        st.comms.signal_strength_dbm = input.signal_strength_dbm;
        st.comms.packet_loss_rate = clamp01(input.packet_loss_rate);
        if (input.radio_connected) {
            st.comms.last_heartbeat_at = now;
        }
        if (input.ack_received) {
            st.comms.last_ack_at = now;
        }
        if (input.mayday_triggered && !st.comms.mayday_active) {
            st.comms.mayday_active = true;
            st.mission.status = FirefighterMissionStatus::EmergencyMayday;
            maydays_triggered_.fetch_add(1U, std::memory_order_relaxed);
        }

        // Breadcrumb ring
        if (st.breadcrumb_history.size() >= config_.max_breadcrumbs &&
            !st.breadcrumb_history.empty()) {
            st.breadcrumb_history.erase(st.breadcrumb_history.begin());
        }
        st.breadcrumb_history.push_back(TrackedTrajectorySample{
            now, st.position, st.velocity, st.speed_m_per_s, st.floor_id, st.zone_id, st.room_id,
            input.radio_connected ? 0.95 : 0.45, domain::ids::SensorId{}, st.movement_state});

        st.predicted_exit_eta_s =
            compute_exit_eta_locked(st.floor_id, st.position, st.speed_m_per_s);

        evaluate_safety_locked(st, now);

        alerts_cnt = st.alerts.size();
        out_state = st;
        packets_ingested_.fetch_add(1U, std::memory_order_relaxed);
        squad_snap = build_snapshot_locked(now);
    }

    const time::Timestamp t1 = current_timestamp();
    if (t1.nanoseconds() >= t0.nanoseconds()) {
        record_latency(t1.nanoseconds() - t0.nanoseconds(), alerts_cnt);
    }
    notify_sinks(squad_snap);
    return out_state;
}

core::Status FirefighterDigitalTwinEngine::assign_mission(
    domain::ids::FirefighterId id,
    FirefighterMissionAssignment mission,
    const time::Timestamp& now) {
    SquadDigitalTwinSnapshot snap;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = firefighters_.find(id);
        if (it == firefighters_.end()) {
            return core::Status::failure(core::ErrorCode::NotFound, "Unknown FirefighterId");
        }
        mission.assigned_at = now;
        if (mission.status == FirefighterMissionStatus::Standby) {
            mission.status = FirefighterMissionStatus::Assigned;
        }
        it->second.mission = std::move(mission);
        evaluate_safety_locked(it->second, now);
        snap = build_snapshot_locked(now);
    }
    notify_sinks(snap);
    return core::Status::success();
}

core::Status FirefighterDigitalTwinEngine::update_mission_status(
    domain::ids::FirefighterId id,
    FirefighterMissionStatus status,
    const time::Timestamp& now) {
    SquadDigitalTwinSnapshot snap;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = firefighters_.find(id);
        if (it == firefighters_.end()) {
            return core::Status::failure(core::ErrorCode::NotFound, "Unknown FirefighterId");
        }
        it->second.mission.status = status;
        evaluate_safety_locked(it->second, now);
        snap = build_snapshot_locked(now);
    }
    notify_sinks(snap);
    return core::Status::success();
}

core::Status FirefighterDigitalTwinEngine::trigger_mayday(
    domain::ids::FirefighterId id,
    const std::string& reason,
    const time::Timestamp& now) {
    SquadDigitalTwinSnapshot snap;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = firefighters_.find(id);
        if (it == firefighters_.end()) {
            return core::Status::failure(core::ErrorCode::NotFound, "Unknown FirefighterId");
        }
        it->second.comms.mayday_active = true;
        it->second.mission.status = FirefighterMissionStatus::EmergencyMayday;
        if (!reason.empty()) {
            it->second.mission.objective_summary = reason;
        }
        maydays_triggered_.fetch_add(1U, std::memory_order_relaxed);
        evaluate_safety_locked(it->second, now);
        snap = build_snapshot_locked(now);
    }
    notify_sinks(snap);
    return core::Status::success();
}

core::Status FirefighterDigitalTwinEngine::clear_mayday(
    domain::ids::FirefighterId id,
    const time::Timestamp& now) {
    SquadDigitalTwinSnapshot snap;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = firefighters_.find(id);
        if (it == firefighters_.end()) {
            return core::Status::failure(core::ErrorCode::NotFound, "Unknown FirefighterId");
        }
        it->second.comms.mayday_active = false;
        it->second.equipment.pass_alarm_active = false;
        it->second.mission.status = FirefighterMissionStatus::Exiting;
        evaluate_safety_locked(it->second, now);
        snap = build_snapshot_locked(now);
    }
    notify_sinks(snap);
    return core::Status::success();
}

SquadDigitalTwinSnapshot FirefighterDigitalTwinEngine::evaluate_watchdog(
    const time::Timestamp& now) {
    SquadDigitalTwinSnapshot snap;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& kv : firefighters_) {
            evaluate_safety_locked(kv.second, now);
        }
        snap = build_snapshot_locked(now);
    }
    notify_sinks(snap);
    return snap;
}

SquadDigitalTwinSnapshot FirefighterDigitalTwinEngine::build_snapshot_locked(
    const time::Timestamp& now) const {
    SquadDigitalTwinSnapshot s;
    s.building_id = building_id_;
    s.captured_at = now;
    s.snapshot_sequence = next_seq_.fetch_add(1U, std::memory_order_relaxed);
    s.total_firefighters = firefighters_.size();
    s.firefighters.reserve(firefighters_.size());

    for (const auto& kv : firefighters_) {
        const auto& f = kv.second;
        if (is_interior_status(f.mission.status)) {
            ++s.interior_active_count;
        }
        if (f.recall_recommended) {
            ++s.recall_recommended_count;
        }
        if (f.needs_rescue_rit) {
            ++s.mayday_or_rit_count;
        }
        s.min_air_minutes_remaining =
            std::min(s.min_air_minutes_remaining, f.air_tank.estimated_minutes_remaining);
        s.min_safety_score = std::min(s.min_safety_score, f.safety_score);
        s.firefighters.push_back(f);
    }

    std::ostringstream oss;
    oss << std::fixed;
    oss.precision(1);
    oss << "Squad=" << s.total_firefighters << " interior=" << s.interior_active_count
        << " recall=" << s.recall_recommended_count << " RIT=" << s.mayday_or_rit_count;
    s.summary = oss.str();
    return s;
}

SquadDigitalTwinSnapshot FirefighterDigitalTwinEngine::snapshot(
    const time::Timestamp& now) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return build_snapshot_locked(now);
}

std::optional<FirefighterDigitalTwinState> FirefighterDigitalTwinEngine::find_firefighter(
    domain::ids::FirefighterId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = firefighters_.find(id);
    if (it == firefighters_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::uint64_t FirefighterDigitalTwinEngine::register_sink(IFirefighterTwinSink* sink) {
    if (sink == nullptr) {
        return 0U;
    }
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, sink, nullptr, true});
    return sid;
}

ScopedFirefighterTwinSink FirefighterDigitalTwinEngine::register_sink_scoped(
    IFirefighterTwinSink* sink) {
    return ScopedFirefighterTwinSink(this, register_sink(sink));
}

ScopedFirefighterTwinSink FirefighterDigitalTwinEngine::register_sink_fn(
    std::string name,
    std::function<core::Status(const SquadDigitalTwinSnapshot&)> callback) {
    if (!callback) {
        return ScopedFirefighterTwinSink{};
    }
    auto owned = std::make_shared<FnFirefighterTwinSink>(std::move(name), std::move(callback));
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.push_back(SinkEntry{sid, nullptr, std::move(owned), true});
    return ScopedFirefighterTwinSink(this, sid);
}

void FirefighterDigitalTwinEngine::unregister_sink(std::uint64_t sink_id) noexcept {
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.erase(std::remove_if(sinks_.begin(), sinks_.end(),
                                [sink_id](const SinkEntry& e) { return e.id == sink_id; }),
                 sinks_.end());
}

void FirefighterDigitalTwinEngine::set_config(FirefighterTwinConfig config) {
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = std::move(config);
}

FirefighterTwinConfig FirefighterDigitalTwinEngine::config() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return config_;
}

FirefighterTwinMetrics FirefighterDigitalTwinEngine::metrics() const noexcept {
    FirefighterTwinMetrics m;
    m.telemetry_packets_ingested = packets_ingested_.load(std::memory_order_relaxed);
    m.alerts_raised = alerts_raised_.load(std::memory_order_relaxed);
    m.maydays_triggered = maydays_triggered_.load(std::memory_order_relaxed);
    m.pass_alarms_triggered = pass_alarms_triggered_.load(std::memory_order_relaxed);
    m.comms_dropouts_detected = comms_dropouts_detected_.load(std::memory_order_relaxed);
    m.sinks_notified = sinks_notified_.load(std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        m.active_firefighters = firefighters_.size();
    }
    {
        std::lock_guard<std::mutex> lock(latency_mutex_);
        m.min_latency_ns = min_latency_ns_;
        m.max_latency_ns = max_latency_ns_;
        m.total_latency_ns = total_latency_ns_;
    }
    return m;
}

void FirefighterDigitalTwinEngine::notify_sinks(const SquadDigitalTwinSnapshot& snapshot) {
    std::vector<SinkEntry> snap;
    {
        std::lock_guard<std::mutex> lock(sink_mutex_);
        snap = sinks_;
    }
    for (const auto& e : snap) {
        if (!e.active) {
            continue;
        }
        IFirefighterTwinSink* target =
            e.owned_sink ? e.owned_sink.get() : e.external_sink;
        if (target != nullptr) {
            (void)target->on_firefighter_twin_updated(snapshot);
            sinks_notified_.fetch_add(1U, std::memory_order_relaxed);
        }
    }
}

void FirefighterDigitalTwinEngine::record_latency(std::uint64_t ns,
                                                  std::size_t alerts_added) noexcept {
    alerts_raised_.fetch_add(static_cast<std::uint64_t>(alerts_added),
                             std::memory_order_relaxed);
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
