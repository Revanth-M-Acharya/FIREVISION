#ifndef FIREVISION_SIMULATION_VIRTUAL_SENSORS_VIRTUAL_SENSOR_TYPES_HPP
#define FIREVISION_SIMULATION_VIRTUAL_SENSORS_VIRTUAL_SENSOR_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "firevision/geometry/geometry.hpp"
#include "firevision/sensors/sensor_types.hpp"
#include "firevision/simulation/simulation_types.hpp"

namespace firevision::simulation {

// Complete set of 18 Phase 5.3 software-only virtual sensor types.
enum class VirtualSensorKind : std::uint8_t {
    ThermalCamera = 0U,
    RgbCamera = 1U,
    Smoke = 2U,
    Temperature = 3U,
    Gas = 4U,
    CO = 5U,
    CO2 = 6U,
    Humidity = 7U,
    Pressure = 8U,
    HeatDetector = 9U,
    FlameDetector = 10U,
    MmWaveRadar = 11U,
    MotionDetector = 12U,
    OccupancyCounter = 13U,
    DoorSensor = 14U,
    WindowSensor = 15U,
    ScbaTelemetry = 16U,
    FirefighterBiometrics = 17U
};

inline constexpr std::size_t kVirtualSensorKindCount = 18U;

[[nodiscard]] constexpr const char* to_string(VirtualSensorKind k) noexcept {
    switch (k) {
        case VirtualSensorKind::ThermalCamera: return "ThermalCamera";
        case VirtualSensorKind::RgbCamera: return "RgbCamera";
        case VirtualSensorKind::Smoke: return "Smoke";
        case VirtualSensorKind::Temperature: return "Temperature";
        case VirtualSensorKind::Gas: return "Gas";
        case VirtualSensorKind::CO: return "CO";
        case VirtualSensorKind::CO2: return "CO2";
        case VirtualSensorKind::Humidity: return "Humidity";
        case VirtualSensorKind::Pressure: return "Pressure";
        case VirtualSensorKind::HeatDetector: return "HeatDetector";
        case VirtualSensorKind::FlameDetector: return "FlameDetector";
        case VirtualSensorKind::MmWaveRadar: return "MmWaveRadar";
        case VirtualSensorKind::MotionDetector: return "MotionDetector";
        case VirtualSensorKind::OccupancyCounter: return "OccupancyCounter";
        case VirtualSensorKind::DoorSensor: return "DoorSensor";
        case VirtualSensorKind::WindowSensor: return "WindowSensor";
        case VirtualSensorKind::ScbaTelemetry: return "ScbaTelemetry";
        case VirtualSensorKind::FirefighterBiometrics: return "FirefighterBiometrics";
    }
    return "Smoke";
}

struct VirtualSensorFaultModel {
    double noise_stddev{0.0};
    double delay_ms{20.0};
    double packet_loss_rate{0.0};
    double calibration_bias_offset{0.0};
    double drift_rate_per_hour{0.0};
    double random_error_rate{0.0};
    double random_error_magnitude{25.0};
    double false_positive_rate{0.0};
    double false_negative_rate{0.0};

    [[nodiscard]] bool operator==(const VirtualSensorFaultModel& other) const noexcept;
};

struct VirtualSensorProfile {
    std::uint64_t sensor_id{1U};
    VirtualSensorKind kind{VirtualSensorKind::Smoke};
    std::uint64_t building_id{1U};
    std::uint64_t floor_id{1U};
    std::uint64_t zone_id{1U};
    std::uint64_t room_id{101U};
    std::uint64_t door_id{0U};
    std::uint64_t window_id{0U};
    std::uint64_t firefighter_id{0U};
    geometry::Point3D position{4.0, 4.0, 2.8};

    double sampling_hz{1.0};
    double signal_strength_dbm{-58.0};
    double battery_percent{100.0};
    double battery_drain_pct_per_hour{0.5};
    double battery_drain_per_sample_pct{0.01};
    bool ac_powered{false};
    bool online{true};
    bool faulted{false};

    VirtualSensorFaultModel fault_model{};
    std::string environment_tag{kSimulatedEnvironmentTag};

    [[nodiscard]] bool operator==(const VirtualSensorProfile& other) const noexcept;
};

struct RoomPhysicalStimulus {
    std::uint64_t room_id{0U};
    std::uint64_t floor_id{1U};
    std::uint64_t zone_id{1U};
    double temperature_c{22.0};
    double smoke_density_ratio{0.0}; // 0..1
    double gas_ppm{0.0};
    double co_ppm{0.0};
    double co2_ppm{420.0};
    double humidity_pct{45.0};
    double pressure_kpa{101.325};
    double heat_flux_kw_m2{0.0};
    bool flame_present{false};
    std::uint32_t occupant_count{0U};
    double motion_intensity{0.0}; // 0..1
    std::uint32_t radar_targets{0U};
    bool window_open{false};
};

struct ResponderPhysicalStimulus {
    std::uint64_t firefighter_id{0U};
    double scba_pressure_bar{290.0};
    double heart_rate_bpm{88.0};
    double body_temperature_c{37.1};
    double air_consumption_l_per_min{42.0};
    bool pass_alarm_active{false};
    bool mayday_active{false};
};

struct VirtualEnvironmentStimulus {
    std::string environment_tag{kSimulatedEnvironmentTag};
    std::map<std::uint64_t, RoomPhysicalStimulus> rooms{};
    std::map<std::uint64_t, bool> door_open_states{};
    std::map<std::uint64_t, bool> window_open_states{};
    std::map<std::uint64_t, ResponderPhysicalStimulus> responders{};
    std::vector<std::uint64_t> offline_sensor_ids{};
    std::vector<std::uint64_t> offline_camera_ids{};
    std::vector<std::uint64_t> comm_loss_zones{};
    std::vector<std::uint64_t> power_failed_floors{};
    bool global_power_failed{false};

    VirtualEnvironmentStimulus() = default;
    ~VirtualEnvironmentStimulus() = default;
    VirtualEnvironmentStimulus(const VirtualEnvironmentStimulus& other);
    VirtualEnvironmentStimulus& operator=(const VirtualEnvironmentStimulus& other);
    VirtualEnvironmentStimulus(VirtualEnvironmentStimulus&&) noexcept = default;
    VirtualEnvironmentStimulus& operator=(VirtualEnvironmentStimulus&&) noexcept = default;
};

struct VirtualSensorTelemetryFrame {
    std::uint64_t sensor_id{0U};
    VirtualSensorKind kind{VirtualSensorKind::Smoke};
    sensors::SensorSample sample{};
    std::uint64_t floor_id{0U};
    std::uint64_t room_id{0U};
    std::uint64_t firefighter_id{0U};
    double signal_strength_dbm{-58.0};
    double battery_percent{100.0};
    double applied_noise{0.0};
    double applied_drift{0.0};
    double latency_ms{0.0};
    bool online{true};
    bool faulted{false};
    bool is_false_positive{false};
    bool is_false_negative{false};
    bool is_random_error{false};
    double scba_pressure_bar{0.0};
    double heart_rate_bpm{0.0};
    double body_temperature_c{0.0};
    std::string environment_tag{kSimulatedEnvironmentTag};

    [[nodiscard]] bool operator==(const VirtualSensorTelemetryFrame& other) const noexcept;
};

struct VirtualSensorValidationReport {
    bool valid{false};
    std::vector<std::string> errors{};

    VirtualSensorValidationReport() = default;
    ~VirtualSensorValidationReport() = default;
    VirtualSensorValidationReport(const VirtualSensorValidationReport& other);
    VirtualSensorValidationReport& operator=(const VirtualSensorValidationReport& other);
    VirtualSensorValidationReport(VirtualSensorValidationReport&&) noexcept = default;
    VirtualSensorValidationReport& operator=(VirtualSensorValidationReport&&) noexcept = default;
};

struct VirtualSensorSimulatorStats {
    std::size_t registered_sensors{0U};
    std::size_t online_sensors{0U};
    std::size_t offline_or_faulted_sensors{0U};
    std::size_t pending_delayed_frames{0U};
    std::uint64_t generated_samples{0U};
    std::uint64_t delivered_frames{0U};
    std::uint64_t dropped_packet_count{0U};
    std::uint64_t false_positive_count{0U};
    std::uint64_t false_negative_count{0U};
    std::uint64_t random_error_count{0U};
    std::uint64_t offline_skip_count{0U};
    std::uint64_t bus_published_count{0U};
    std::uint64_t bus_rejected_count{0U};
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_VIRTUAL_SENSORS_VIRTUAL_SENSOR_TYPES_HPP
