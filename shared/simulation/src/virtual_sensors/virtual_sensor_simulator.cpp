#include "firevision/simulation/virtual_sensors/virtual_sensor_simulator.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace firevision::simulation {

namespace {

constexpr double kTwoPi = 6.28318530717958647692;

bool contains_u64(const std::vector<std::uint64_t>& vec, std::uint64_t id) noexcept {
    return id != 0U && std::find(vec.begin(), vec.end(), id) != vec.end();
}

void append_unique_u64(std::vector<std::uint64_t>& dst, const std::vector<std::uint64_t>& src) {
    for (const auto id : src) {
        if (id != 0U && std::find(dst.begin(), dst.end(), id) == dst.end()) {
            dst.push_back(id);
        }
    }
}

struct CleanMeasurement {
    sensors::SensorPayloadKind payload_kind{sensors::SensorPayloadKind::Scalar};
    double value{0.0};
    bool binary_state{false};
    std::int64_t integer_count{0};
    std::uint32_t frame_w{0U};
    std::uint32_t frame_h{0U};
    std::uint32_t frame_bytes{0U};
    std::uint32_t targets{0U};
    double safe_baseline{0.0};
    double false_pos_value{1.0};
    bool hazard_active{false};
    bool supports_false_flags{true};
    const char* unit{""};
    double scba_bar{0.0};
    double hr_bpm{0.0};
    double body_temp_c{0.0};
};

CleanMeasurement sample_clean_truth(const VirtualSensorProfile& prof,
                                    const VirtualEnvironmentStimulus& stim) {
    CleanMeasurement m{};
    RoomPhysicalStimulus room{};
    if (const auto it = stim.rooms.find(prof.room_id); it != stim.rooms.end()) {
        room = it->second;
    }
    ResponderPhysicalStimulus resp{};
    if (prof.firefighter_id != 0U) {
        if (const auto rit = stim.responders.find(prof.firefighter_id);
            rit != stim.responders.end()) {
            resp = rit->second;
        }
    }

    switch (prof.kind) {
        case VirtualSensorKind::ThermalCamera:
            m.payload_kind = sensors::SensorPayloadKind::ThermalFrame;
            m.value = room.temperature_c;
            m.frame_w = 320U;
            m.frame_h = 240U;
            m.frame_bytes = 320U * 240U * 2U;
            m.targets = room.flame_present ? 1U : 0U;
            m.safe_baseline = 22.0;
            m.false_pos_value = 380.0;
            m.hazard_active = room.temperature_c >= 65.0 || room.flame_present;
            m.unit = "C";
            break;
        case VirtualSensorKind::RgbCamera:
            m.payload_kind = sensors::SensorPayloadKind::RgbFrame;
            m.value = std::max(0.0, 1.0 - room.smoke_density_ratio) * 100.0;
            m.frame_w = 1280U;
            m.frame_h = 720U;
            m.frame_bytes = 1280U * 720U * 3U;
            m.targets = room.occupant_count;
            m.safe_baseline = 98.0;
            m.false_pos_value = 25.0;
            m.hazard_active = room.flame_present || room.smoke_density_ratio >= 0.20;
            m.unit = "%vis";
            break;
        case VirtualSensorKind::Smoke:
            m.payload_kind = sensors::SensorPayloadKind::Scalar;
            m.value = std::clamp(room.smoke_density_ratio * 100.0, 0.0, 100.0);
            m.safe_baseline = 0.2;
            m.false_pos_value = 42.0;
            m.hazard_active = room.smoke_density_ratio >= 0.08;
            m.unit = "%obs";
            break;
        case VirtualSensorKind::Temperature:
            m.payload_kind = sensors::SensorPayloadKind::Scalar;
            m.value = room.temperature_c;
            m.safe_baseline = 22.0;
            m.false_pos_value = 92.0;
            m.hazard_active = room.temperature_c >= 55.0;
            m.unit = "C";
            break;
        case VirtualSensorKind::Gas:
            m.payload_kind = sensors::SensorPayloadKind::Scalar;
            m.value = room.gas_ppm;
            m.safe_baseline = 5.0;
            m.false_pos_value = 1200.0;
            m.hazard_active = room.gas_ppm >= 200.0;
            m.unit = "ppm";
            break;
        case VirtualSensorKind::CO:
            m.payload_kind = sensors::SensorPayloadKind::Scalar;
            m.value = room.co_ppm;
            m.safe_baseline = 1.0;
            m.false_pos_value = 180.0;
            m.hazard_active = room.co_ppm >= 35.0;
            m.unit = "ppm";
            break;
        case VirtualSensorKind::CO2:
            m.payload_kind = sensors::SensorPayloadKind::Scalar;
            m.value = room.co2_ppm;
            m.safe_baseline = 420.0;
            m.false_pos_value = 5500.0;
            m.hazard_active = room.co2_ppm >= 2500.0;
            m.unit = "ppm";
            break;
        case VirtualSensorKind::Humidity:
            m.payload_kind = sensors::SensorPayloadKind::Scalar;
            m.value = std::clamp(room.humidity_pct, 0.0, 100.0);
            m.safe_baseline = 45.0;
            m.false_pos_value = 95.0;
            m.hazard_active = room.humidity_pct >= 85.0 || room.humidity_pct <= 12.0;
            m.unit = "%RH";
            break;
        case VirtualSensorKind::Pressure:
            m.payload_kind = sensors::SensorPayloadKind::Scalar;
            m.value = room.pressure_kpa;
            m.safe_baseline = 101.325;
            m.false_pos_value = 115.0;
            m.hazard_active = std::fabs(room.pressure_kpa - 101.325) >= 3.0;
            m.unit = "kPa";
            break;
        case VirtualSensorKind::HeatDetector:
            m.payload_kind = sensors::SensorPayloadKind::Scalar;
            m.value = std::max(room.heat_flux_kw_m2, (room.temperature_c - 22.0) * 0.15);
            m.binary_state = room.temperature_c >= 58.0 || room.heat_flux_kw_m2 >= 5.0;
            m.safe_baseline = 0.0;
            m.false_pos_value = 14.0;
            m.hazard_active = m.binary_state;
            m.unit = "kW/m2";
            break;
        case VirtualSensorKind::FlameDetector:
            m.payload_kind = sensors::SensorPayloadKind::BinaryState;
            m.binary_state = room.flame_present;
            m.value = room.flame_present ? 1.0 : 0.0;
            m.safe_baseline = 0.0;
            m.false_pos_value = 1.0;
            m.hazard_active = room.flame_present;
            m.unit = "bool";
            break;
        case VirtualSensorKind::MmWaveRadar:
            m.payload_kind = sensors::SensorPayloadKind::RadarTargets;
            m.targets = std::max(room.radar_targets, room.occupant_count);
            m.value = static_cast<double>(m.targets);
            m.integer_count = static_cast<std::int64_t>(m.targets);
            m.safe_baseline = 0.0;
            m.false_pos_value = 2.0;
            m.hazard_active = m.targets > 0U;
            m.unit = "targets";
            break;
        case VirtualSensorKind::MotionDetector:
            m.payload_kind = sensors::SensorPayloadKind::BinaryState;
            m.binary_state = room.motion_intensity >= 0.15 || room.occupant_count > 0U;
            m.value = room.motion_intensity;
            m.safe_baseline = 0.0;
            m.false_pos_value = 0.85;
            m.hazard_active = m.binary_state;
            m.unit = "motion";
            break;
        case VirtualSensorKind::OccupancyCounter:
            m.payload_kind = sensors::SensorPayloadKind::IntegerCount;
            m.integer_count = static_cast<std::int64_t>(room.occupant_count);
            m.value = static_cast<double>(room.occupant_count);
            m.safe_baseline = 0.0;
            m.false_pos_value = 3.0;
            m.hazard_active = room.occupant_count > 0U;
            m.unit = "persons";
            break;
        case VirtualSensorKind::DoorSensor: {
            bool is_open = false;
            const std::uint64_t did = prof.door_id != 0U ? prof.door_id : prof.room_id;
            if (const auto dit = stim.door_open_states.find(did); dit != stim.door_open_states.end()) {
                is_open = dit->second;
            }
            m.payload_kind = sensors::SensorPayloadKind::BinaryState;
            m.binary_state = is_open;
            m.value = is_open ? 1.0 : 0.0;
            m.safe_baseline = 0.0;
            m.false_pos_value = 1.0;
            m.hazard_active = is_open;
            m.unit = "open";
            break;
        }
        case VirtualSensorKind::WindowSensor: {
            bool is_open = room.window_open;
            if (prof.window_id != 0U) {
                if (const auto wit = stim.window_open_states.find(prof.window_id);
                    wit != stim.window_open_states.end()) {
                    is_open = wit->second;
                }
            }
            m.payload_kind = sensors::SensorPayloadKind::BinaryState;
            m.binary_state = is_open;
            m.value = is_open ? 1.0 : 0.0;
            m.safe_baseline = 0.0;
            m.false_pos_value = 1.0;
            m.hazard_active = is_open;
            m.unit = "open";
            break;
        }
        case VirtualSensorKind::ScbaTelemetry:
            m.payload_kind = sensors::SensorPayloadKind::Scalar;
            m.value = resp.scba_pressure_bar;
            m.binary_state = resp.scba_pressure_bar <= 60.0 || resp.pass_alarm_active;
            m.scba_bar = resp.scba_pressure_bar;
            m.safe_baseline = 280.0;
            m.false_pos_value = 25.0;
            m.hazard_active = m.binary_state;
            m.unit = "bar";
            break;
        case VirtualSensorKind::FirefighterBiometrics:
            m.payload_kind = sensors::SensorPayloadKind::Scalar;
            m.value = resp.heart_rate_bpm;
            m.binary_state = resp.heart_rate_bpm >= 175.0 || resp.body_temperature_c >= 39.2 ||
                             resp.mayday_active;
            m.hr_bpm = resp.heart_rate_bpm;
            m.body_temp_c = resp.body_temperature_c;
            m.safe_baseline = 82.0;
            m.false_pos_value = 188.0;
            m.hazard_active = m.binary_state;
            m.unit = "bpm";
            break;
    }
    return m;
}

} // namespace

sensors::UniversalSensorType to_universal_sensor_type(VirtualSensorKind kind) noexcept {
    switch (kind) {
        case VirtualSensorKind::ThermalCamera: return sensors::UniversalSensorType::ThermalCamera;
        case VirtualSensorKind::RgbCamera: return sensors::UniversalSensorType::RgbCamera;
        case VirtualSensorKind::Smoke: return sensors::UniversalSensorType::Smoke;
        case VirtualSensorKind::Temperature: return sensors::UniversalSensorType::Temperature;
        case VirtualSensorKind::Gas: return sensors::UniversalSensorType::Gas;
        case VirtualSensorKind::CO: return sensors::UniversalSensorType::CO;
        case VirtualSensorKind::CO2: return sensors::UniversalSensorType::CO2;
        case VirtualSensorKind::Humidity: return sensors::UniversalSensorType::Humidity;
        case VirtualSensorKind::Pressure: return sensors::UniversalSensorType::Pressure;
        case VirtualSensorKind::HeatDetector: return sensors::UniversalSensorType::Heat;
        case VirtualSensorKind::FlameDetector: return sensors::UniversalSensorType::Flame;
        case VirtualSensorKind::MmWaveRadar: return sensors::UniversalSensorType::Radar;
        case VirtualSensorKind::MotionDetector: return sensors::UniversalSensorType::Motion;
        case VirtualSensorKind::OccupancyCounter: return sensors::UniversalSensorType::Occupancy;
        case VirtualSensorKind::DoorSensor: return sensors::UniversalSensorType::Door;
        case VirtualSensorKind::WindowSensor: return sensors::UniversalSensorType::Window;
        case VirtualSensorKind::ScbaTelemetry: return sensors::UniversalSensorType::Pressure;
        case VirtualSensorKind::FirefighterBiometrics: return sensors::UniversalSensorType::Heat;
    }
    return sensors::UniversalSensorType::Smoke;
}

VirtualSensorKind from_universal_sensor_type(sensors::UniversalSensorType type) noexcept {
    switch (type) {
        case sensors::UniversalSensorType::ThermalCamera: return VirtualSensorKind::ThermalCamera;
        case sensors::UniversalSensorType::RgbCamera: return VirtualSensorKind::RgbCamera;
        case sensors::UniversalSensorType::Smoke: return VirtualSensorKind::Smoke;
        case sensors::UniversalSensorType::Temperature: return VirtualSensorKind::Temperature;
        case sensors::UniversalSensorType::Gas: return VirtualSensorKind::Gas;
        case sensors::UniversalSensorType::CO: return VirtualSensorKind::CO;
        case sensors::UniversalSensorType::CO2: return VirtualSensorKind::CO2;
        case sensors::UniversalSensorType::Humidity: return VirtualSensorKind::Humidity;
        case sensors::UniversalSensorType::Pressure: return VirtualSensorKind::Pressure;
        case sensors::UniversalSensorType::Heat: return VirtualSensorKind::HeatDetector;
        case sensors::UniversalSensorType::Flame: return VirtualSensorKind::FlameDetector;
        case sensors::UniversalSensorType::Radar: return VirtualSensorKind::MmWaveRadar;
        case sensors::UniversalSensorType::Motion: return VirtualSensorKind::MotionDetector;
        case sensors::UniversalSensorType::Occupancy: return VirtualSensorKind::OccupancyCounter;
        case sensors::UniversalSensorType::Door: return VirtualSensorKind::DoorSensor;
        case sensors::UniversalSensorType::Window: return VirtualSensorKind::WindowSensor;
        default: return VirtualSensorKind::Smoke;
    }
}

VirtualSensorValidationReport VirtualSensorValidator::validate_profile(
    const VirtualSensorProfile& p) {
    VirtualSensorValidationReport rep{};
    if (p.environment_tag != kSimulatedEnvironmentTag) {
        rep.errors.push_back("VirtualSensorProfile environment_tag must equal SIMULATED");
    }
    if (p.sensor_id == 0U) {
        rep.errors.push_back("sensor_id must be non-zero");
    }
    if (!std::isfinite(p.sampling_hz) || p.sampling_hz <= 0.0 || p.sampling_hz > 1000.0) {
        rep.errors.push_back("sampling_hz must be in (0, 1000]");
    }
    if (!std::isfinite(p.battery_percent) || p.battery_percent < 0.0 ||
        p.battery_percent > 100.0) {
        rep.errors.push_back("battery_percent must be in [0, 100]");
    }
    if (!std::isfinite(p.fault_model.delay_ms) || p.fault_model.delay_ms < 0.0) {
        rep.errors.push_back("delay_ms must be finite and >= 0");
    }
    if (!std::isfinite(p.fault_model.noise_stddev) || p.fault_model.noise_stddev < 0.0) {
        rep.errors.push_back("noise_stddev must be finite and >= 0");
    }
    auto check_prob = [&](const char* label, double v) {
        if (!std::isfinite(v) || v < 0.0 || v > 1.0) {
            rep.errors.push_back(std::string(label) + " must be in [0, 1]");
        }
    };
    check_prob("packet_loss_rate", p.fault_model.packet_loss_rate);
    check_prob("random_error_rate", p.fault_model.random_error_rate);
    check_prob("false_positive_rate", p.fault_model.false_positive_rate);
    check_prob("false_negative_rate", p.fault_model.false_negative_rate);
    rep.valid = rep.errors.empty();
    return rep;
}

VirtualEnvironmentStimulus apply_event_effects_to_stimulus(
    const VirtualEnvironmentStimulus& baseline,
    const SimulationWorldEffectsSnapshot& effects) {
    VirtualEnvironmentStimulus out = baseline;
    out.environment_tag = kSimulatedEnvironmentTag;

    for (const auto& kv : effects.room_effects) {
        auto& r = out.rooms[kv.first];
        r.room_id = kv.first;
        const auto& eff = kv.second;
        if (eff.has_active_fire) {
            r.flame_present = true;
            r.temperature_c =
                std::max(r.temperature_c, 85.0 + eff.fire_intensity_kw * 0.16);
            r.heat_flux_kw_m2 =
                std::max(r.heat_flux_kw_m2, eff.fire_intensity_kw * 0.012);
            r.co_ppm = std::max(r.co_ppm, 50.0 + eff.fire_intensity_kw * 0.15);
            r.co2_ppm = std::max(r.co2_ppm, 1200.0 + eff.fire_intensity_kw * 2.5);
        }
        if (eff.flashover_occurred) {
            r.temperature_c = std::max(r.temperature_c, 680.0);
            r.heat_flux_kw_m2 = std::max(r.heat_flux_kw_m2, 35.0);
            r.flame_present = true;
        }
        if (eff.smoke_density_ratio > 0.0) {
            r.smoke_density_ratio = std::max(r.smoke_density_ratio, eff.smoke_density_ratio);
            r.co_ppm = std::max(r.co_ppm, eff.smoke_density_ratio * 250.0);
        }
        if (eff.gas_ppm > 0.0) {
            r.gas_ppm = std::max(r.gas_ppm, eff.gas_ppm);
        }
        if (eff.explosion_damage_ratio > 0.0) {
            r.pressure_kpa = std::max(r.pressure_kpa, 101.325 + eff.explosion_damage_ratio * 25.0);
        }
    }

    for (const auto& dv : effects.door_open_states) {
        out.door_open_states[dv.first] = dv.second;
    }

    append_unique_u64(out.offline_sensor_ids, effects.failed_sensor_ids);
    append_unique_u64(out.offline_camera_ids, effects.failed_camera_ids);
    append_unique_u64(out.comm_loss_zones, effects.comm_loss_zones);
    append_unique_u64(out.power_failed_floors, effects.power_failed_floors);
    out.global_power_failed = out.global_power_failed || effects.global_power_failed;

    for (const auto fid : effects.mayday_firefighter_ids) {
        auto& rf = out.responders[fid];
        rf.firefighter_id = fid;
        rf.mayday_active = true;
    }
    for (const auto fid : effects.pass_alarm_firefighter_ids) {
        auto& rf = out.responders[fid];
        rf.firefighter_id = fid;
        rf.pass_alarm_active = true;
    }

    return out;
}

VirtualSensorSimulator::VirtualSensorSimulator(std::string simulator_id,
                                               std::uint64_t start_time_ns,
                                               std::uint64_t seed)
    : id_(std::move(simulator_id)),
      seed_(seed),
      start_time_ns_(start_time_ns),
      prng_(seed),
      sim_clock_(id_ + "-clock", start_time_ns, time::ClockDomain::Steady) {}

void VirtualSensorSimulator::attach_event_bus(events::EventBus* bus) noexcept {
    std::lock_guard<std::mutex> lk(mutex_);
    event_bus_ = bus;
}

core::Status VirtualSensorSimulator::register_sensor(VirtualSensorProfile profile) {
    const auto rep = VirtualSensorValidator::validate_profile(profile);
    if (!rep.valid) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, rep.errors.front());
    }
    std::lock_guard<std::mutex> lk(mutex_);
    if (sensors_.find(profile.sensor_id) != sensors_.end()) {
        return core::Status::failure(core::ErrorCode::AlreadyExists,
                                     "Duplicate virtual sensor_id");
    }
    SensorRuntimeState st{};
    st.profile = std::move(profile);
    st.next_sample_time_s = 0.0;
    sensors_.emplace(st.profile.sensor_id, std::move(st));
    return core::Status::success();
}

core::Result<std::size_t> VirtualSensorSimulator::register_from_facility(
    const ScenarioFacilitySnapshot& facility,
    const VirtualSensorFaultModel& default_fault_model) {
    std::size_t added = 0U;
    for (const auto& s : facility.sensors) {
        VirtualSensorProfile p{};
        p.sensor_id = s.sensor_id;
        p.kind = from_universal_sensor_type(s.type);
        p.building_id = facility.building_id;
        p.floor_id = s.floor_id;
        p.room_id = s.room_id;
        p.zone_id = s.floor_id;
        p.position = s.position;
        p.sampling_hz = std::max(0.1, s.sampling_hz);
        p.signal_strength_dbm = s.signal_strength_dbm;
        p.battery_percent = s.battery_percent;
        p.online = s.online;
        p.faulted = s.faulted;
        p.fault_model = default_fault_model;
        p.fault_model.calibration_bias_offset = s.drift_offset;
        p.environment_tag = kSimulatedEnvironmentTag;
        if (register_sensor(std::move(p)).ok()) {
            ++added;
        }
    }
    return added;
}

core::Status VirtualSensorSimulator::set_sensor_online(std::uint64_t sensor_id, bool online) {
    std::lock_guard<std::mutex> lk(mutex_);
    auto it = sensors_.find(sensor_id);
    if (it == sensors_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Sensor not found");
    }
    it->second.profile.online = online;
    return core::Status::success();
}

core::Status VirtualSensorSimulator::set_sensor_faulted(std::uint64_t sensor_id, bool faulted) {
    std::lock_guard<std::mutex> lk(mutex_);
    auto it = sensors_.find(sensor_id);
    if (it == sensors_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Sensor not found");
    }
    it->second.profile.faulted = faulted;
    return core::Status::success();
}

core::Status VirtualSensorSimulator::set_signal_strength(std::uint64_t sensor_id, double dbm) {
    std::lock_guard<std::mutex> lk(mutex_);
    auto it = sensors_.find(sensor_id);
    if (it == sensors_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Sensor not found");
    }
    it->second.profile.signal_strength_dbm = dbm;
    return core::Status::success();
}

core::Status VirtualSensorSimulator::set_battery_percent(std::uint64_t sensor_id, double pct) {
    if (!std::isfinite(pct) || pct < 0.0 || pct > 100.0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument, "Invalid battery percentage");
    }
    std::lock_guard<std::mutex> lk(mutex_);
    auto it = sensors_.find(sensor_id);
    if (it == sensors_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Sensor not found");
    }
    it->second.profile.battery_percent = pct;
    return core::Status::success();
}

core::Status VirtualSensorSimulator::reset_calibration_drift(std::uint64_t sensor_id) {
    std::lock_guard<std::mutex> lk(mutex_);
    auto it = sensors_.find(sensor_id);
    if (it == sensors_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Sensor not found");
    }
    it->second.accumulated_drift = 0.0;
    it->second.profile.fault_model.calibration_bias_offset = 0.0;
    return core::Status::success();
}

std::vector<VirtualSensorTelemetryFrame> VirtualSensorSimulator::step(
    double dt_seconds,
    const VirtualEnvironmentStimulus& stimulus) {
    std::vector<VirtualSensorTelemetryFrame> delivered;
    if (!std::isfinite(dt_seconds) || dt_seconds < 0.0) {
        return delivered;
    }

    std::lock_guard<std::mutex> lk(mutex_);
    const std::uint64_t prev_ns = sim_clock_.now().nanoseconds();
    const double prev_elapsed_s =
        prev_ns >= start_time_ns_
            ? static_cast<double>(prev_ns - start_time_ns_) / 1'000'000'000.0
            : 0.0;
    const double target_elapsed_s = prev_elapsed_s + dt_seconds;
    const std::uint64_t target_ns =
        start_time_ns_ + static_cast<std::uint64_t>(std::llround(target_elapsed_s * 1'000'000'000.0));
    sim_clock_.set_time(time::Timestamp(target_ns, time::ClockDomain::Steady));

    for (auto& kv : sensors_) {
        auto& st = kv.second;
        auto& prof = st.profile;
        const double period_s = 1.0 / std::max(0.001, prof.sampling_hz);

        // Passive battery drain over dt
        if (!prof.ac_powered && prof.online && !prof.faulted) {
            prof.battery_percent = std::max(
                0.0, prof.battery_percent - prof.battery_drain_pct_per_hour * (dt_seconds / 3600.0));
            if (prof.battery_percent <= 0.0) {
                prof.online = false;
            }
        }

        std::size_t ticks_in_step = 0U;
        while (st.next_sample_time_s <= target_elapsed_s + 1e-12 && ticks_in_step < 512U) {
            const double sample_t_s = st.next_sample_time_s;
            st.next_sample_time_s += period_s;
            ++ticks_in_step;

            // Advance deterministic calibration drift per sampling period
            st.accumulated_drift += prof.fault_model.drift_rate_per_hour * (period_s / 3600.0);

            double eff_rssi = prof.signal_strength_dbm;
            if (is_effect_offline_locked(prof, stimulus, eff_rssi)) {
                ++stats_.offline_skip_count;
                continue;
            }

            if (!prof.ac_powered) {
                prof.battery_percent =
                    std::max(0.0, prof.battery_percent - prof.battery_drain_per_sample_pct);
                if (prof.battery_percent <= 0.0) {
                    prof.online = false;
                    ++stats_.offline_skip_count;
                    continue;
                }
            }

            // Deterministic packet loss drop check (plus severe RF fade <= -110 dBm)
            const double effective_loss =
                eff_rssi <= -110.0 ? 1.0 : std::clamp(prof.fault_model.packet_loss_rate, 0.0, 1.0);
            if (effective_loss > 0.0 && prng_.next_unit_double() < effective_loss) {
                ++stats_.dropped_packet_count;
                continue;
            }

            const CleanMeasurement clean = sample_clean_truth(prof, stimulus);
            double raw_v = clean.value;
            bool bin_state = clean.binary_state;
            bool is_fp = false;
            bool is_fn = false;
            bool is_err = false;

            if (clean.supports_false_flags) {
                if (!clean.hazard_active && prof.fault_model.false_positive_rate > 0.0 &&
                    prng_.next_unit_double() < prof.fault_model.false_positive_rate) {
                    is_fp = true;
                    raw_v = clean.false_pos_value;
                    bin_state = true;
                    ++stats_.false_positive_count;
                } else if (clean.hazard_active && prof.fault_model.false_negative_rate > 0.0 &&
                           prng_.next_unit_double() < prof.fault_model.false_negative_rate) {
                    is_fn = true;
                    raw_v = clean.safe_baseline;
                    bin_state = false;
                    ++stats_.false_negative_count;
                }
            }

            const double noise_v =
                prof.fault_model.noise_stddev > 0.0
                    ? next_gaussian_locked() * prof.fault_model.noise_stddev
                    : 0.0;
            double random_err_v = 0.0;
            if (prof.fault_model.random_error_rate > 0.0 &&
                prng_.next_unit_double() < prof.fault_model.random_error_rate) {
                is_err = true;
                const double sign = prng_.next_unit_double() >= 0.5 ? 1.0 : -1.0;
                random_err_v = sign * prof.fault_model.random_error_magnitude;
                ++stats_.random_error_count;
            }

            const double total_drift =
                prof.fault_model.calibration_bias_offset + st.accumulated_drift;
            const double noisy_raw = raw_v + noise_v + random_err_v;
            const double cal_val = noisy_raw + total_drift;

            const std::uint64_t event_ns =
                start_time_ns_ +
                static_cast<std::uint64_t>(std::llround(sample_t_s * 1'000'000'000.0));
            const std::uint64_t delay_ns =
                static_cast<std::uint64_t>(std::llround(prof.fault_model.delay_ms * 1'000'000.0));
            const std::uint64_t receive_ns = event_ns + delay_ns;

            const bool comms_degraded = eff_rssi < -90.0;
            const double conf = compute_confidence_locked(
                st, eff_rssi, std::fabs(total_drift), comms_degraded, is_err, is_fn, is_fp);

            VirtualSensorTelemetryFrame frame{};
            frame.sensor_id = prof.sensor_id;
            frame.kind = prof.kind;
            frame.floor_id = prof.floor_id;
            frame.room_id = prof.room_id;
            frame.firefighter_id = prof.firefighter_id;
            frame.signal_strength_dbm = eff_rssi;
            frame.battery_percent = prof.battery_percent;
            frame.applied_noise = noise_v;
            frame.applied_drift = total_drift;
            frame.latency_ms = prof.fault_model.delay_ms;
            frame.online = true;
            frame.faulted = prof.faulted;
            frame.is_false_positive = is_fp;
            frame.is_false_negative = is_fn;
            frame.is_random_error = is_err;
            frame.scba_pressure_bar =
                prof.kind == VirtualSensorKind::ScbaTelemetry ? cal_val : clean.scba_bar;
            frame.heart_rate_bpm =
                prof.kind == VirtualSensorKind::FirefighterBiometrics ? cal_val : clean.hr_bpm;
            frame.body_temperature_c = clean.body_temp_c;
            frame.environment_tag = kSimulatedEnvironmentTag;

            sensors::SensorSample& ss = frame.sample;
            ss.sensor_id = domain::ids::SensorId(prof.sensor_id);
            ss.type = to_universal_sensor_type(prof.kind);
            ss.sequence = st.next_sequence++;
            ss.payload_kind = clean.payload_kind;
            ss.raw_value = noisy_raw;
            ss.calibrated_value = cal_val;
            ss.binary_state = bin_state;
            ss.integer_count =
                clean.payload_kind == sensors::SensorPayloadKind::IntegerCount ||
                        clean.payload_kind == sensors::SensorPayloadKind::RadarTargets
                    ? static_cast<std::int64_t>(std::llround(std::max(0.0, cal_val)))
                    : clean.integer_count;
            ss.frame_width = clean.frame_w;
            ss.frame_height = clean.frame_h;
            ss.frame_payload_bytes = clean.frame_bytes;
            ss.target_count = clean.targets;
            ss.confidence = conf;
            ss.quality = sensors::SensorDataQuality::Simulated;
            ss.event_time = time::Timestamp(event_ns, time::ClockDomain::Steady);
            ss.receive_time = time::Timestamp(receive_ns, time::ClockDomain::Steady);
            ss.unit_symbol = clean.unit;
            ss.calibration_id = "sim-cal-v1";
            ss.simulated = true;

            ++stats_.generated_samples;
            delayed_queue_.push_back(DelayedEntry{receive_ns, std::move(frame)});
        }
    }

    // Release delayed frames whose receive_time <= current target_ns in deterministic order
    std::stable_sort(delayed_queue_.begin(), delayed_queue_.end(),
                     [](const DelayedEntry& a, const DelayedEntry& b) {
                         if (a.release_time_ns != b.release_time_ns) {
                             return a.release_time_ns < b.release_time_ns;
                         }
                         if (a.frame.sensor_id != b.frame.sensor_id) {
                             return a.frame.sensor_id < b.frame.sensor_id;
                         }
                         return a.frame.sample.sequence < b.frame.sample.sequence;
                     });

    std::vector<DelayedEntry> remaining;
    remaining.reserve(delayed_queue_.size());
    for (auto& de : delayed_queue_) {
        if (de.release_time_ns <= target_ns) {
            if (auto sit = sensors_.find(de.frame.sensor_id); sit != sensors_.end()) {
                sit->second.last_delivered = de.frame;
            }
            emit_bus_frame_locked(de.frame);
            ++stats_.delivered_frames;
            delivered.push_back(std::move(de.frame));
        } else {
            remaining.push_back(std::move(de));
        }
    }
    delayed_queue_ = std::move(remaining);
    return delivered;
}

void VirtualSensorSimulator::reset() {
    std::lock_guard<std::mutex> lk(mutex_);
    prng_ = DeterministicPrng(seed_);
    sim_clock_.set_time(time::Timestamp(start_time_ns_, time::ClockDomain::Steady));
    delayed_queue_.clear();
    stats_ = VirtualSensorSimulatorStats{};
    for (auto& kv : sensors_) {
        kv.second.next_sample_time_s = 0.0;
        kv.second.accumulated_drift = 0.0;
        kv.second.next_sequence = 1U;
        kv.second.last_delivered.reset();
    }
}

void VirtualSensorSimulator::clear() {
    std::lock_guard<std::mutex> lk(mutex_);
    prng_ = DeterministicPrng(seed_);
    sim_clock_.set_time(time::Timestamp(start_time_ns_, time::ClockDomain::Steady));
    sensors_.clear();
    delayed_queue_.clear();
    stats_ = VirtualSensorSimulatorStats{};
}

std::optional<VirtualSensorProfile> VirtualSensorSimulator::find_sensor(
    std::uint64_t sensor_id) const {
    std::lock_guard<std::mutex> lk(mutex_);
    const auto it = sensors_.find(sensor_id);
    if (it == sensors_.end()) {
        return std::nullopt;
    }
    return it->second.profile;
}

std::vector<VirtualSensorProfile> VirtualSensorSimulator::sensors() const {
    std::lock_guard<std::mutex> lk(mutex_);
    std::vector<VirtualSensorProfile> out;
    out.reserve(sensors_.size());
    for (const auto& kv : sensors_) {
        out.push_back(kv.second.profile);
    }
    return out;
}

std::optional<VirtualSensorTelemetryFrame> VirtualSensorSimulator::latest_frame(
    std::uint64_t sensor_id) const {
    std::lock_guard<std::mutex> lk(mutex_);
    const auto it = sensors_.find(sensor_id);
    if (it == sensors_.end()) {
        return std::nullopt;
    }
    return it->second.last_delivered;
}

VirtualSensorSimulatorStats VirtualSensorSimulator::statistics() const {
    std::lock_guard<std::mutex> lk(mutex_);
    VirtualSensorSimulatorStats s = stats_;
    s.registered_sensors = sensors_.size();
    s.pending_delayed_frames = delayed_queue_.size();
    s.online_sensors = 0U;
    s.offline_or_faulted_sensors = 0U;
    for (const auto& kv : sensors_) {
        const auto& p = kv.second.profile;
        if (p.online && !p.faulted && p.battery_percent > 0.0) {
            ++s.online_sensors;
        } else {
            ++s.offline_or_faulted_sensors;
        }
    }
    return s;
}

time::Timestamp VirtualSensorSimulator::simulation_time() const noexcept {
    return sim_clock_.now();
}

double VirtualSensorSimulator::elapsed_seconds() const noexcept {
    const std::uint64_t now_ns = sim_clock_.now().nanoseconds();
    if (now_ns <= start_time_ns_) {
        return 0.0;
    }
    return static_cast<double>(now_ns - start_time_ns_) / 1'000'000'000.0;
}

double VirtualSensorSimulator::next_gaussian_locked() noexcept {
    const double u1 = std::max(1e-12, prng_.next_unit_double());
    const double u2 = prng_.next_unit_double();
    return std::sqrt(-2.0 * std::log(u1)) * std::cos(kTwoPi * u2);
}

bool VirtualSensorSimulator::is_effect_offline_locked(
    const VirtualSensorProfile& prof,
    const VirtualEnvironmentStimulus& stim,
    double& out_effective_rssi) const noexcept {
    out_effective_rssi = prof.signal_strength_dbm;
    if (!prof.online || prof.faulted || (!prof.ac_powered && prof.battery_percent <= 0.0)) {
        return true;
    }
    if (contains_u64(stim.offline_sensor_ids, prof.sensor_id)) {
        return true;
    }
    if ((prof.kind == VirtualSensorKind::ThermalCamera ||
         prof.kind == VirtualSensorKind::RgbCamera) &&
        contains_u64(stim.offline_camera_ids, prof.sensor_id)) {
        return true;
    }
    if (prof.ac_powered &&
        (stim.global_power_failed || contains_u64(stim.power_failed_floors, prof.floor_id))) {
        return true;
    }
    if (contains_u64(stim.comm_loss_zones, prof.zone_id)) {
        out_effective_rssi = -120.0;
        return true;
    }
    if (const auto rit = stim.rooms.find(prof.room_id); rit != stim.rooms.end()) {
        out_effective_rssi -= rit->second.smoke_density_ratio * 12.0;
    }
    return false;
}

double VirtualSensorSimulator::compute_confidence_locked(
    const SensorRuntimeState& st,
    double effective_rssi,
    double drift_abs,
    bool comms_degraded,
    bool is_random_err,
    bool is_fn,
    bool is_fp) const noexcept {
    double c = 1.0;
    if (effective_rssi < -85.0) {
        c -= std::min(0.4, (-85.0 - effective_rssi) * 0.015);
    }
    if (comms_degraded) {
        c -= 0.15;
    }
    if (!st.profile.ac_powered && st.profile.battery_percent < 20.0) {
        c -= (20.0 - st.profile.battery_percent) * 0.01;
    }
    if (drift_abs > 1.0) {
        c -= std::min(0.25, drift_abs * 0.02);
    }
    if (st.profile.fault_model.noise_stddev > 0.0) {
        c -= std::min(0.15, st.profile.fault_model.noise_stddev * 0.01);
    }
    if (is_random_err) {
        c -= 0.35;
    }
    if (is_fn || is_fp) {
        c -= 0.25;
    }
    return std::clamp(c, 0.05, 1.0);
}

void VirtualSensorSimulator::emit_bus_frame_locked(const VirtualSensorTelemetryFrame& frame) {
    if (event_bus_ == nullptr) {
        return;
    }
    events::EventSource src{"firevision.simulation.virtual_sensor", id_, frame.sensor_id};
    const events::EventPriority prio =
        (frame.sample.binary_state || frame.is_false_positive || frame.is_random_error)
            ? events::EventPriority::High
            : events::EventPriority::Normal;
    events::BusEvent ev = events::make_bus_event(
        events::SupportedEventKind::SensorUpdated,
        std::move(src),
        frame.sample.receive_time,
        prio,
        std::string(to_string(frame.kind)) + " synthetic sample",
        frame.sensor_id);
    ev.metadata.attributes.emplace_back("environment", kSimulatedEnvironmentTag);
    ev.metadata.attributes.emplace_back("sensor_kind", to_string(frame.kind));
    ev.metadata.attributes.emplace_back("confidence", std::to_string(frame.sample.confidence));

    const auto res = event_bus_->publish_event(std::move(ev));
    if (res.accepted) {
        ++stats_.bus_published_count;
    } else {
        ++stats_.bus_rejected_count;
    }
}

} // namespace firevision::simulation
