#ifndef FIREVISION_SENSORS_SENSOR_TYPES_HPP
#define FIREVISION_SENSORS_SENSOR_TYPES_HPP

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/domain/entities.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

inline constexpr std::size_t kMaxUniversalSensors = 65536U;
inline constexpr std::size_t kMaxSensorMetadataBytes = 128U;
inline constexpr std::size_t kDefaultSampleHistoryCapacity = 64U;
inline constexpr serialization::ContractVersion kUniversalSensorContractVersion{1U, 0U, 0U};

enum class UniversalSensorType : std::uint16_t {
    Unspecified = 0U,
    Smoke = 1U,
    Temperature = 2U,
    CO = 3U,
    CO2 = 4U,
    Heat = 5U,
    Flame = 6U,
    Radar = 7U,
    ThermalCamera = 8U,
    RgbCamera = 9U,
    Motion = 10U,
    Occupancy = 11U,
    Door = 12U,
    Window = 13U,
    Water = 14U,
    Pressure = 15U,
    Humidity = 16U,
    Gas = 17U,
    Sprinkler = 18U,
    FireAlarm = 19U,
    ManualSwitch = 20U,
    Power = 21U,
    UPS = 22U,
    Elevator = 23U,
    HVAC = 24U,
    Ventilation = 25U
};

inline constexpr std::size_t kSupportedSensorTypeCount = 25U;

enum class SensorCategory : std::uint8_t {
    Unknown = 0U,
    HazardDetection = 1U,
    Environmental = 2U,
    VisionAndRadar = 3U,
    OccupancyAndAccess = 4U,
    LifeSafetyActuation = 5U,
    BuildingInfrastructure = 6U
};

enum class SensorPayloadKind : std::uint8_t {
    Unspecified = 0U,
    Scalar = 1U,
    BinaryState = 2U,
    IntegerCount = 3U,
    ThermalFrame = 4U,
    RgbFrame = 5U,
    RadarTargets = 6U
};

enum class SensorOperationalStatus : std::uint8_t {
    Provisioned = 0U,
    Initializing = 1U,
    Active = 2U,
    Standby = 3U,
    Maintenance = 4U,
    Faulted = 5U,
    Decommissioned = 6U
};

enum class SensorHealth : std::uint8_t {
    Unknown = 0U,
    Healthy = 1U,
    Degraded = 2U,
    Offline = 3U,
    Faulted = 4U,
    Uncalibrated = 5U,
    Tampered = 6U
};

enum class SensorDataQuality : std::uint8_t {
    Unknown = 0U,
    Good = 1U,
    Suspect = 2U,
    OutOfRange = 3U,
    CalibrationExpired = 4U,
    Stale = 5U,
    Simulated = 6U
};

struct SensorMetadata {
    std::string name{};
    std::string model{};
    std::string manufacturer{};
    std::string serial_number{};
    std::string firmware_version{};
    std::string hardware_revision{};
    std::uint32_t sampling_period_ms{1000U};
    std::vector<std::string> tags{};

    [[nodiscard]] bool operator==(const SensorMetadata& other) const noexcept;
};

struct SensorLocation {
    geometry::Point3D position{};
    double orientation_yaw_deg{0.0};
    double orientation_pitch_deg{0.0};
    geometry::BoundingBox coverage_volume{};

    [[nodiscard]] bool operator==(const SensorLocation& other) const noexcept;
};

struct SensorBuildingMapping {
    domain::ids::BuildingId building_id{};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    domain::ids::RoomId room_id{};
    std::uint64_t attached_asset_id{0U};
    std::string mount_surface{};

    [[nodiscard]] bool operator==(const SensorBuildingMapping& other) const noexcept;
};

struct SensorCalibration {
    std::string calibration_id{"cal-default-v1"};
    double gain{1.0};
    double offset{0.0};
    double min_valid_value{0.0};
    double max_valid_value{1000.0};
    time::Timestamp calibrated_at{};
    time::Timestamp expires_at{};
    std::chrono::milliseconds calibration_ttl{std::chrono::hours(24 * 365)};
    bool calibrated{false};

    [[nodiscard]] bool is_expired_at(const time::Timestamp& now) const noexcept;
    [[nodiscard]] double apply(double raw_value) const noexcept;
    [[nodiscard]] bool is_in_range(double calibrated_value) const noexcept;

    [[nodiscard]] bool operator==(const SensorCalibration& other) const noexcept;
};

struct SensorOwner {
    std::string component{};
    std::string service_instance{};
    std::string operator_group{};
    std::uint64_t owner_thread_token{0U};

    [[nodiscard]] bool operator==(const SensorOwner& other) const noexcept;
};

struct SensorRuntimeStatistics {
    std::uint64_t samples_accepted{0U};
    std::uint64_t samples_rejected{0U};
    std::uint64_t out_of_range_count{0U};
    std::uint64_t duplicate_sequence_count{0U};
    std::uint64_t stale_count{0U};
    std::uint64_t fault_count{0U};
    std::uint64_t events_published{0U};
    std::uint64_t last_sequence{0U};
    std::uint64_t min_latency_ns{0U};
    std::uint64_t max_latency_ns{0U};
    std::uint64_t total_latency_ns{0U};

    [[nodiscard]] double average_latency_ns() const noexcept;
    void record_sample(std::uint64_t sequence, std::uint64_t latency_ns, bool in_range) noexcept;

    [[nodiscard]] bool operator==(const SensorRuntimeStatistics& other) const noexcept;
};

struct SensorCapabilities {
    SensorCategory category{SensorCategory::Unknown};
    SensorPayloadKind payload_kind{SensorPayloadKind::Unspecified};
    bool safety_critical{false};
    bool supports_actuation_feedback{false};
    double default_min_value{0.0};
    double default_max_value{1000.0};
    std::chrono::milliseconds default_max_age{std::chrono::milliseconds(5000)};
    std::string unit_symbol{};

    [[nodiscard]] bool operator==(const SensorCapabilities& other) const noexcept;
};

struct UniversalSensorDescriptor final : public serialization::Serializable {
    domain::ids::SensorId id{};
    UniversalSensorType type{UniversalSensorType::Unspecified};
    SensorMetadata metadata{};
    SensorLocation location{};
    SensorBuildingMapping building_mapping{};
    SensorCalibration calibration{};
    SensorOperationalStatus status{SensorOperationalStatus::Provisioned};
    SensorHealth health{SensorHealth::Unknown};
    double confidence{0.0};
    SensorDataQuality quality{SensorDataQuality::Unknown};
    time::Timestamp created_at{};
    time::Timestamp updated_at{};
    time::Timestamp last_sample_at{};
    std::chrono::milliseconds max_reading_age{std::chrono::milliseconds(5000)};
    SensorOwner owner{};
    SensorRuntimeStatistics statistics{};
    SensorCapabilities capabilities{};

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kUniversalSensorContractVersion;
    }

    [[nodiscard]] domain::Sensor to_domain_sensor() const;

    [[nodiscard]] bool operator==(const UniversalSensorDescriptor& other) const noexcept;
};

struct SensorSample final : public serialization::Serializable {
    domain::ids::SensorId sensor_id{};
    UniversalSensorType type{UniversalSensorType::Unspecified};
    std::uint64_t sequence{0U};
    SensorPayloadKind payload_kind{SensorPayloadKind::Unspecified};
    double raw_value{0.0};
    double calibrated_value{0.0};
    bool binary_state{false};
    std::int64_t integer_count{0};
    std::uint32_t frame_width{0U};
    std::uint32_t frame_height{0U};
    std::uint32_t frame_payload_bytes{0U};
    std::uint32_t target_count{0U};
    double confidence{0.0};
    SensorDataQuality quality{SensorDataQuality::Unknown};
    time::Timestamp event_time{};
    time::Timestamp receive_time{};
    std::string unit_symbol{};
    std::string calibration_id{};
    bool simulated{false};

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kUniversalSensorContractVersion;
    }

    [[nodiscard]] bool operator==(const SensorSample& other) const noexcept;
};

[[nodiscard]] constexpr const char* to_string(UniversalSensorType type) noexcept {
    switch (type) {
        case UniversalSensorType::Unspecified: return "Unspecified";
        case UniversalSensorType::Smoke: return "Smoke";
        case UniversalSensorType::Temperature: return "Temperature";
        case UniversalSensorType::CO: return "CO";
        case UniversalSensorType::CO2: return "CO2";
        case UniversalSensorType::Heat: return "Heat";
        case UniversalSensorType::Flame: return "Flame";
        case UniversalSensorType::Radar: return "Radar";
        case UniversalSensorType::ThermalCamera: return "ThermalCamera";
        case UniversalSensorType::RgbCamera: return "RgbCamera";
        case UniversalSensorType::Motion: return "Motion";
        case UniversalSensorType::Occupancy: return "Occupancy";
        case UniversalSensorType::Door: return "Door";
        case UniversalSensorType::Window: return "Window";
        case UniversalSensorType::Water: return "Water";
        case UniversalSensorType::Pressure: return "Pressure";
        case UniversalSensorType::Humidity: return "Humidity";
        case UniversalSensorType::Gas: return "Gas";
        case UniversalSensorType::Sprinkler: return "Sprinkler";
        case UniversalSensorType::FireAlarm: return "FireAlarm";
        case UniversalSensorType::ManualSwitch: return "ManualSwitch";
        case UniversalSensorType::Power: return "Power";
        case UniversalSensorType::UPS: return "UPS";
        case UniversalSensorType::Elevator: return "Elevator";
        case UniversalSensorType::HVAC: return "HVAC";
        case UniversalSensorType::Ventilation: return "Ventilation";
    }
    return "Unspecified";
}

[[nodiscard]] UniversalSensorType sensor_type_from_string(const std::string& name) noexcept;
[[nodiscard]] const std::vector<UniversalSensorType>& all_supported_sensor_types() noexcept;

[[nodiscard]] constexpr const char* to_string(SensorCategory category) noexcept {
    switch (category) {
        case SensorCategory::Unknown: return "Unknown";
        case SensorCategory::HazardDetection: return "HazardDetection";
        case SensorCategory::Environmental: return "Environmental";
        case SensorCategory::VisionAndRadar: return "VisionAndRadar";
        case SensorCategory::OccupancyAndAccess: return "OccupancyAndAccess";
        case SensorCategory::LifeSafetyActuation: return "LifeSafetyActuation";
        case SensorCategory::BuildingInfrastructure: return "BuildingInfrastructure";
    }
    return "Unknown";
}

[[nodiscard]] constexpr const char* to_string(SensorOperationalStatus status) noexcept {
    switch (status) {
        case SensorOperationalStatus::Provisioned: return "Provisioned";
        case SensorOperationalStatus::Initializing: return "Initializing";
        case SensorOperationalStatus::Active: return "Active";
        case SensorOperationalStatus::Standby: return "Standby";
        case SensorOperationalStatus::Maintenance: return "Maintenance";
        case SensorOperationalStatus::Faulted: return "Faulted";
        case SensorOperationalStatus::Decommissioned: return "Decommissioned";
    }
    return "Provisioned";
}

[[nodiscard]] constexpr const char* to_string(SensorHealth health) noexcept {
    switch (health) {
        case SensorHealth::Unknown: return "Unknown";
        case SensorHealth::Healthy: return "Healthy";
        case SensorHealth::Degraded: return "Degraded";
        case SensorHealth::Offline: return "Offline";
        case SensorHealth::Faulted: return "Faulted";
        case SensorHealth::Uncalibrated: return "Uncalibrated";
        case SensorHealth::Tampered: return "Tampered";
    }
    return "Unknown";
}

[[nodiscard]] constexpr const char* to_string(SensorDataQuality quality) noexcept {
    switch (quality) {
        case SensorDataQuality::Unknown: return "Unknown";
        case SensorDataQuality::Good: return "Good";
        case SensorDataQuality::Suspect: return "Suspect";
        case SensorDataQuality::OutOfRange: return "OutOfRange";
        case SensorDataQuality::CalibrationExpired: return "CalibrationExpired";
        case SensorDataQuality::Stale: return "Stale";
        case SensorDataQuality::Simulated: return "Simulated";
    }
    return "Unknown";
}

[[nodiscard]] SensorCapabilities default_capabilities_for(UniversalSensorType type);

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_TYPES_HPP
