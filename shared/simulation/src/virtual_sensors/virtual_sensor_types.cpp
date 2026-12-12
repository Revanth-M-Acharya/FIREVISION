#include "firevision/simulation/virtual_sensors/virtual_sensor_types.hpp"

#include <cmath>

namespace firevision::simulation {

namespace {

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& item : src) {
        dst.push_back(item);
    }
}

[[nodiscard]] bool approx_eq(double a, double b) noexcept {
    if (std::isnan(a) || std::isnan(b)) {
        return false;
    }
    return std::fabs(a - b) <= 1e-9;
}

} // namespace

bool VirtualSensorFaultModel::operator==(const VirtualSensorFaultModel& other) const noexcept {
    return approx_eq(noise_stddev, other.noise_stddev) &&
           approx_eq(delay_ms, other.delay_ms) &&
           approx_eq(packet_loss_rate, other.packet_loss_rate) &&
           approx_eq(calibration_bias_offset, other.calibration_bias_offset) &&
           approx_eq(drift_rate_per_hour, other.drift_rate_per_hour) &&
           approx_eq(random_error_rate, other.random_error_rate) &&
           approx_eq(random_error_magnitude, other.random_error_magnitude) &&
           approx_eq(false_positive_rate, other.false_positive_rate) &&
           approx_eq(false_negative_rate, other.false_negative_rate);
}

bool VirtualSensorProfile::operator==(const VirtualSensorProfile& other) const noexcept {
    return sensor_id == other.sensor_id &&
           kind == other.kind &&
           building_id == other.building_id &&
           floor_id == other.floor_id &&
           zone_id == other.zone_id &&
           room_id == other.room_id &&
           door_id == other.door_id &&
           window_id == other.window_id &&
           firefighter_id == other.firefighter_id &&
           approx_eq(position.x, other.position.x) &&
           approx_eq(position.y, other.position.y) &&
           approx_eq(position.z, other.position.z) &&
           approx_eq(sampling_hz, other.sampling_hz) &&
           approx_eq(signal_strength_dbm, other.signal_strength_dbm) &&
           approx_eq(battery_percent, other.battery_percent) &&
           approx_eq(battery_drain_pct_per_hour, other.battery_drain_pct_per_hour) &&
           approx_eq(battery_drain_per_sample_pct, other.battery_drain_per_sample_pct) &&
           ac_powered == other.ac_powered &&
           online == other.online &&
           faulted == other.faulted &&
           fault_model == other.fault_model &&
           environment_tag == other.environment_tag;
}

VirtualEnvironmentStimulus::VirtualEnvironmentStimulus(
    const VirtualEnvironmentStimulus& other)
    : environment_tag(other.environment_tag),
      rooms(other.rooms),
      door_open_states(other.door_open_states),
      window_open_states(other.window_open_states),
      responders(other.responders),
      global_power_failed(other.global_power_failed) {
    copy_vec(offline_sensor_ids, other.offline_sensor_ids);
    copy_vec(offline_camera_ids, other.offline_camera_ids);
    copy_vec(comm_loss_zones, other.comm_loss_zones);
    copy_vec(power_failed_floors, other.power_failed_floors);
}

VirtualEnvironmentStimulus& VirtualEnvironmentStimulus::operator=(
    const VirtualEnvironmentStimulus& other) {
    if (this == &other) {
        return *this;
    }
    environment_tag = other.environment_tag;
    rooms = other.rooms;
    door_open_states = other.door_open_states;
    window_open_states = other.window_open_states;
    responders = other.responders;
    copy_vec(offline_sensor_ids, other.offline_sensor_ids);
    copy_vec(offline_camera_ids, other.offline_camera_ids);
    copy_vec(comm_loss_zones, other.comm_loss_zones);
    copy_vec(power_failed_floors, other.power_failed_floors);
    global_power_failed = other.global_power_failed;
    return *this;
}

bool VirtualSensorTelemetryFrame::operator==(
    const VirtualSensorTelemetryFrame& other) const noexcept {
    return sensor_id == other.sensor_id &&
           kind == other.kind &&
           sample == other.sample &&
           floor_id == other.floor_id &&
           room_id == other.room_id &&
           firefighter_id == other.firefighter_id &&
           approx_eq(signal_strength_dbm, other.signal_strength_dbm) &&
           approx_eq(battery_percent, other.battery_percent) &&
           approx_eq(applied_noise, other.applied_noise) &&
           approx_eq(applied_drift, other.applied_drift) &&
           approx_eq(latency_ms, other.latency_ms) &&
           online == other.online &&
           faulted == other.faulted &&
           is_false_positive == other.is_false_positive &&
           is_false_negative == other.is_false_negative &&
           is_random_error == other.is_random_error &&
           approx_eq(scba_pressure_bar, other.scba_pressure_bar) &&
           approx_eq(heart_rate_bpm, other.heart_rate_bpm) &&
           approx_eq(body_temperature_c, other.body_temperature_c) &&
           environment_tag == other.environment_tag;
}

VirtualSensorValidationReport::VirtualSensorValidationReport(
    const VirtualSensorValidationReport& other)
    : valid(other.valid) {
    copy_vec(errors, other.errors);
}

VirtualSensorValidationReport& VirtualSensorValidationReport::operator=(
    const VirtualSensorValidationReport& other) {
    if (this == &other) {
        return *this;
    }
    valid = other.valid;
    copy_vec(errors, other.errors);
    return *this;
}

} // namespace firevision::simulation
