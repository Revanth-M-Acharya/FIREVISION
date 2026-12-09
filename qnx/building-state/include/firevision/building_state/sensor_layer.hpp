#ifndef FIREVISION_BUILDING_STATE_SENSOR_LAYER_HPP
#define FIREVISION_BUILDING_STATE_SENSOR_LAYER_HPP

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "firevision/building_state/building_identity.hpp"
#include "firevision/building_state/static_building_digital_model.hpp"
#include "firevision/core/status.hpp"
#include "firevision/domain/entities.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"
#include "firevision/units/units.hpp"
#include "firevision/validation/validation.hpp"

namespace firevision::building_state {

inline constexpr std::size_t kMaxRegisteredSensors = 32768U;
inline constexpr std::size_t kMaxStoredMeasurements = 4096U;
inline constexpr std::size_t kMaxSensorStringBytes = 64U;
inline constexpr std::size_t kMaxFramePayloadBytes = 65536U;
inline constexpr std::uint32_t kSensorLayerMagic = 0x4656534EU; // "FVSN"
inline constexpr serialization::ContractVersion kSensorLayerContractVersion{1U, 0U, 0U};

enum class SensorType : std::uint8_t {
    Unspecified = 0U,
    ThermalCamera = 1U,
    RgbCamera = 2U,
    MmWaveRadar = 3U,
    SmokeDetector = 4U,
    TemperatureSensor = 5U,
    GasSensor = 6U,
    DoorSensor = 7U,
    MotionSensor = 8U
};

enum class SensorHealthStatus : std::uint8_t {
    Unknown = 0U,
    Online = 1U,
    Degraded = 2U,
    Offline = 3U,
    Faulted = 4U,
    Uncalibrated = 5U
};

enum class ReadingQuality : std::uint8_t {
    Unknown = 0U,
    Valid = 1U,
    Suspect = 2U,
    OutOfRange = 3U,
    Stale = 4U,
    CalibrationExpired = 5U,
    Simulated = 6U
};

struct CalibrationMetadata {
    std::string calibration_version{};
    time::Timestamp calibrated_at{};
    time::Timestamp expires_at{};
    double scale_factor{1.0};
    double offset{0.0};
    bool valid{false};

    [[nodiscard]] bool is_expired_at(const time::Timestamp& now) const noexcept {
        return !valid || expires_at < now;
    }

    [[nodiscard]] bool operator==(const CalibrationMetadata& other) const noexcept {
        return calibration_version == other.calibration_version &&
               calibrated_at == other.calibrated_at && expires_at == other.expires_at &&
               scale_factor == other.scale_factor && offset == other.offset &&
               valid == other.valid;
    }
};

struct SensorRegistrationRecord {
    domain::ids::SensorId id{};
    SensorType type{SensorType::Unspecified};
    domain::ids::FloorId floor_id{};
    domain::ids::ZoneId zone_id{};
    geometry::Point3D position{};
    std::string source_id{};
    ProvenanceKind provenance{ProvenanceKind::Unspecified};
    SensorHealthStatus health{SensorHealthStatus::Unknown};
    CalibrationMetadata calibration{};
    time::Duration max_reading_age{};

    [[nodiscard]] domain::Sensor to_domain_sensor() const;

    [[nodiscard]] bool operator==(const SensorRegistrationRecord& other) const noexcept {
        return id == other.id && type == other.type && floor_id == other.floor_id &&
               zone_id == other.zone_id && position == other.position &&
               source_id == other.source_id && provenance == other.provenance &&
               health == other.health && calibration == other.calibration &&
               max_reading_age == other.max_reading_age;
    }
};

/**
 * @brief Raw timestamped sensor measurement contract (no perception/fusion applied).
 */
struct RawSensorMeasurement final : public serialization::Serializable {
    domain::ids::SensorId sensor_id{};
    std::uint64_t sequence{0U};
    SensorType type{SensorType::Unspecified};
    ProvenanceKind provenance{ProvenanceKind::Unspecified};
    ReadingQuality quality{ReadingQuality::Unknown};
    double confidence{0.0};
    time::Timestamp event_time{};
    time::Timestamp receive_time{};
    std::string calibration_version{};

    // Typed scalar values according to SensorType:
    units::Temperature temperature{};
    units::SmokeDensity smoke_density{};
    units::GasConcentration gas_concentration{};
    bool binary_state{false}; // Door open or motion detected

    // Bounded raw frame metadata for ThermalCamera / RgbCamera / MmWaveRadar (no CV processing):
    std::uint32_t frame_width{0U};
    std::uint32_t frame_height{0U};
    std::uint32_t frame_payload_bytes{0U};

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kSensorLayerContractVersion;
    }

    [[nodiscard]] bool operator==(const RawSensorMeasurement& other) const noexcept {
        return sensor_id == other.sensor_id && sequence == other.sequence &&
               type == other.type && provenance == other.provenance &&
               quality == other.quality && confidence == other.confidence &&
               event_time == other.event_time && receive_time == other.receive_time &&
               calibration_version == other.calibration_version &&
               temperature == other.temperature && smoke_density == other.smoke_density &&
               gas_concentration == other.gas_concentration &&
               binary_state == other.binary_state && frame_width == other.frame_width &&
               frame_height == other.frame_height &&
               frame_payload_bytes == other.frame_payload_bytes;
    }
};

/**
 * @brief Thread-safe, bounded sensor registry and raw measurement intake (Phase 2.3).
 * @note Raw measurements are never promoted to validated world truth here.
 */
class SensorRegistry {
public:
    explicit SensorRegistry(const StaticBuildingDigitalModel& static_model);

    [[nodiscard]] core::Status register_sensor(const SensorRegistrationRecord& record);
    [[nodiscard]] core::Status update_health(domain::ids::SensorId sensor_id,
                                             SensorHealthStatus new_health);
    [[nodiscard]] core::Status restore_sensors(
        const std::vector<SensorRegistrationRecord>& records);
    [[nodiscard]] core::Result<RawSensorMeasurement> ingest_measurement(
        RawSensorMeasurement measurement,
        const time::Timestamp& now);

    [[nodiscard]] core::Result<SensorRegistrationRecord> get_sensor(
        domain::ids::SensorId sensor_id) const;
    [[nodiscard]] std::vector<SensorRegistrationRecord> list_sensors() const;
    [[nodiscard]] std::vector<RawSensorMeasurement> recent_measurements() const;
    [[nodiscard]] std::size_t sensor_count() const noexcept;

private:
    const StaticBuildingDigitalModel& static_model_;
    mutable std::mutex mutex_;
    std::map<domain::ids::SensorId, SensorRegistrationRecord> sensors_;
    std::set<std::pair<domain::ids::SensorId, std::uint64_t>> seen_sequences_;
    std::deque<RawSensorMeasurement> measurements_;
};

class RawSensorMeasurementValidator final : public validation::Validator<RawSensorMeasurement> {
public:
    void add_rule(const validation::ValidationRule<RawSensorMeasurement>& rule) override;
    [[nodiscard]] validation::ValidationReport validate(
        const RawSensorMeasurement& subject,
        const validation::ValidationContext& context) const override;

private:
    std::vector<const validation::ValidationRule<RawSensorMeasurement>*> custom_rules_;
};

class RawSensorMeasurementSerializer final : public serialization::BinarySerializer,
                                             public serialization::Deserializer {
public:
    [[nodiscard]] std::vector<std::uint8_t> serialize_bytes(
        const serialization::Serializable& obj) const override;

    [[nodiscard]] bool deserialize_bytes(const std::vector<std::uint8_t>& data,
                                         serialization::Serializable& out_obj) const override;
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_SENSOR_LAYER_HPP
