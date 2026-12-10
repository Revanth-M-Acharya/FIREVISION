#include "firevision/sensors/sensor_types.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>

namespace firevision::sensors {

namespace {

std::string to_lower_ascii(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

} // namespace

bool SensorMetadata::operator==(const SensorMetadata& other) const noexcept {
    return name == other.name && model == other.model && manufacturer == other.manufacturer &&
           serial_number == other.serial_number && firmware_version == other.firmware_version &&
           hardware_revision == other.hardware_revision &&
           sampling_period_ms == other.sampling_period_ms && tags == other.tags;
}

bool SensorLocation::operator==(const SensorLocation& other) const noexcept {
    return position == other.position && orientation_yaw_deg == other.orientation_yaw_deg &&
           orientation_pitch_deg == other.orientation_pitch_deg &&
           coverage_volume.min_corner == other.coverage_volume.min_corner &&
           coverage_volume.max_corner == other.coverage_volume.max_corner;
}

bool SensorBuildingMapping::operator==(const SensorBuildingMapping& other) const noexcept {
    return building_id == other.building_id && floor_id == other.floor_id &&
           zone_id == other.zone_id && room_id == other.room_id &&
           attached_asset_id == other.attached_asset_id && mount_surface == other.mount_surface;
}

bool SensorCalibration::is_expired_at(const time::Timestamp& now) const noexcept {
    if (!calibrated) {
        return true;
    }
    if (expires_at.nanoseconds() == 0U) {
        return false;
    }
    return expires_at < now;
}

double SensorCalibration::apply(double raw_value) const noexcept {
    if (!std::isfinite(raw_value)) {
        return raw_value;
    }
    return (gain * raw_value) + offset;
}

bool SensorCalibration::is_in_range(double calibrated_value) const noexcept {
    if (!std::isfinite(calibrated_value)) {
        return false;
    }
    return calibrated_value >= min_valid_value && calibrated_value <= max_valid_value;
}

bool SensorCalibration::operator==(const SensorCalibration& other) const noexcept {
    return calibration_id == other.calibration_id && gain == other.gain && offset == other.offset &&
           min_valid_value == other.min_valid_value && max_valid_value == other.max_valid_value &&
           calibrated_at == other.calibrated_at && expires_at == other.expires_at &&
           calibration_ttl == other.calibration_ttl && calibrated == other.calibrated;
}

bool SensorOwner::operator==(const SensorOwner& other) const noexcept {
    return component == other.component && service_instance == other.service_instance &&
           operator_group == other.operator_group &&
           owner_thread_token == other.owner_thread_token;
}

double SensorRuntimeStatistics::average_latency_ns() const noexcept {
    if (samples_accepted == 0U) {
        return 0.0;
    }
    return static_cast<double>(total_latency_ns) / static_cast<double>(samples_accepted);
}

void SensorRuntimeStatistics::record_sample(std::uint64_t sequence,
                                            std::uint64_t latency_ns,
                                            bool in_range) noexcept {
    ++samples_accepted;
    last_sequence = sequence;
    if (samples_accepted == 1U || latency_ns < min_latency_ns) {
        min_latency_ns = latency_ns;
    }
    if (latency_ns > max_latency_ns) {
        max_latency_ns = latency_ns;
    }
    total_latency_ns += latency_ns;
    if (!in_range) {
        ++out_of_range_count;
    }
}

bool SensorRuntimeStatistics::operator==(const SensorRuntimeStatistics& other) const noexcept {
    return samples_accepted == other.samples_accepted &&
           samples_rejected == other.samples_rejected &&
           out_of_range_count == other.out_of_range_count &&
           duplicate_sequence_count == other.duplicate_sequence_count &&
           stale_count == other.stale_count && fault_count == other.fault_count &&
           events_published == other.events_published && last_sequence == other.last_sequence &&
           min_latency_ns == other.min_latency_ns && max_latency_ns == other.max_latency_ns &&
           total_latency_ns == other.total_latency_ns;
}

bool SensorCapabilities::operator==(const SensorCapabilities& other) const noexcept {
    return category == other.category && payload_kind == other.payload_kind &&
           safety_critical == other.safety_critical &&
           supports_actuation_feedback == other.supports_actuation_feedback &&
           default_min_value == other.default_min_value &&
           default_max_value == other.default_max_value &&
           default_max_age == other.default_max_age && unit_symbol == other.unit_symbol;
}

domain::Sensor UniversalSensorDescriptor::to_domain_sensor() const {
    domain::Sensor out;
    out.id = id;
    out.zone_id = building_mapping.zone_id;
    out.position = domain::Coordinate3D{location.position.x, location.position.y, location.position.z};
    out.kind = to_string(type);
    out.online = (status == SensorOperationalStatus::Active && health == SensorHealth::Healthy);
    return out;
}

bool UniversalSensorDescriptor::operator==(const UniversalSensorDescriptor& other) const noexcept {
    return id == other.id && type == other.type && metadata == other.metadata &&
           location == other.location && building_mapping == other.building_mapping &&
           calibration == other.calibration && status == other.status && health == other.health &&
           confidence == other.confidence && quality == other.quality &&
           created_at == other.created_at && updated_at == other.updated_at &&
           last_sample_at == other.last_sample_at && max_reading_age == other.max_reading_age &&
           owner == other.owner && statistics == other.statistics &&
           capabilities == other.capabilities;
}

bool SensorSample::operator==(const SensorSample& other) const noexcept {
    return sensor_id == other.sensor_id && type == other.type && sequence == other.sequence &&
           payload_kind == other.payload_kind && raw_value == other.raw_value &&
           calibrated_value == other.calibrated_value && binary_state == other.binary_state &&
           integer_count == other.integer_count && frame_width == other.frame_width &&
           frame_height == other.frame_height &&
           frame_payload_bytes == other.frame_payload_bytes &&
           target_count == other.target_count && confidence == other.confidence &&
           quality == other.quality && event_time == other.event_time &&
           receive_time == other.receive_time && unit_symbol == other.unit_symbol &&
           calibration_id == other.calibration_id && simulated == other.simulated;
}

UniversalSensorType sensor_type_from_string(const std::string& name) noexcept {
    const std::string norm = to_lower_ascii(name);
    static const std::map<std::string, UniversalSensorType> kLookup = {
        {"smoke", UniversalSensorType::Smoke},
        {"temperature", UniversalSensorType::Temperature},
        {"co", UniversalSensorType::CO},
        {"co2", UniversalSensorType::CO2},
        {"heat", UniversalSensorType::Heat},
        {"flame", UniversalSensorType::Flame},
        {"radar", UniversalSensorType::Radar},
        {"thermalcamera", UniversalSensorType::ThermalCamera},
        {"thermal_camera", UniversalSensorType::ThermalCamera},
        {"rgbcamera", UniversalSensorType::RgbCamera},
        {"rgb_camera", UniversalSensorType::RgbCamera},
        {"motion", UniversalSensorType::Motion},
        {"occupancy", UniversalSensorType::Occupancy},
        {"door", UniversalSensorType::Door},
        {"window", UniversalSensorType::Window},
        {"water", UniversalSensorType::Water},
        {"pressure", UniversalSensorType::Pressure},
        {"humidity", UniversalSensorType::Humidity},
        {"gas", UniversalSensorType::Gas},
        {"sprinkler", UniversalSensorType::Sprinkler},
        {"firealarm", UniversalSensorType::FireAlarm},
        {"fire_alarm", UniversalSensorType::FireAlarm},
        {"manualswitch", UniversalSensorType::ManualSwitch},
        {"manual_switch", UniversalSensorType::ManualSwitch},
        {"power", UniversalSensorType::Power},
        {"ups", UniversalSensorType::UPS},
        {"elevator", UniversalSensorType::Elevator},
        {"hvac", UniversalSensorType::HVAC},
        {"ventilation", UniversalSensorType::Ventilation},
    };
    const auto it = kLookup.find(norm);
    return (it != kLookup.end()) ? it->second : UniversalSensorType::Unspecified;
}

const std::vector<UniversalSensorType>& all_supported_sensor_types() noexcept {
    static const std::vector<UniversalSensorType> kTypes = {
        UniversalSensorType::Smoke,       UniversalSensorType::Temperature,
        UniversalSensorType::CO,          UniversalSensorType::CO2,
        UniversalSensorType::Heat,        UniversalSensorType::Flame,
        UniversalSensorType::Radar,       UniversalSensorType::ThermalCamera,
        UniversalSensorType::RgbCamera,   UniversalSensorType::Motion,
        UniversalSensorType::Occupancy,   UniversalSensorType::Door,
        UniversalSensorType::Window,      UniversalSensorType::Water,
        UniversalSensorType::Pressure,    UniversalSensorType::Humidity,
        UniversalSensorType::Gas,         UniversalSensorType::Sprinkler,
        UniversalSensorType::FireAlarm,   UniversalSensorType::ManualSwitch,
        UniversalSensorType::Power,       UniversalSensorType::UPS,
        UniversalSensorType::Elevator,    UniversalSensorType::HVAC,
        UniversalSensorType::Ventilation,
    };
    return kTypes;
}

SensorCapabilities default_capabilities_for(UniversalSensorType type) {
    switch (type) {
        case UniversalSensorType::Smoke:
            return {SensorCategory::HazardDetection, SensorPayloadKind::Scalar, true, false,
                    0.0, 20.0, std::chrono::milliseconds(3000), "1/m"};
        case UniversalSensorType::Temperature:
            return {SensorCategory::Environmental, SensorPayloadKind::Scalar, true, false,
                    200.0, 1800.0, std::chrono::milliseconds(5000), "K"};
        case UniversalSensorType::CO:
            return {SensorCategory::HazardDetection, SensorPayloadKind::Scalar, true, false,
                    0.0, 10000.0, std::chrono::milliseconds(3000), "ppm"};
        case UniversalSensorType::CO2:
            return {SensorCategory::Environmental, SensorPayloadKind::Scalar, false, false,
                    0.0, 50000.0, std::chrono::milliseconds(5000), "ppm"};
        case UniversalSensorType::Heat:
            return {SensorCategory::HazardDetection, SensorPayloadKind::Scalar, true, false,
                    0.0, 200.0, std::chrono::milliseconds(3000), "kW/m^2"};
        case UniversalSensorType::Flame:
            return {SensorCategory::HazardDetection, SensorPayloadKind::BinaryState, true, false,
                    0.0, 1.0, std::chrono::milliseconds(1500), "bool"};
        case UniversalSensorType::Radar:
            return {SensorCategory::VisionAndRadar, SensorPayloadKind::RadarTargets, true, false,
                    0.0, 256.0, std::chrono::milliseconds(2000), "targets"};
        case UniversalSensorType::ThermalCamera:
            return {SensorCategory::VisionAndRadar, SensorPayloadKind::ThermalFrame, true, false,
                    200.0, 1800.0, std::chrono::milliseconds(2000), "K"};
        case UniversalSensorType::RgbCamera:
            return {SensorCategory::VisionAndRadar, SensorPayloadKind::RgbFrame, false, false,
                    0.0, 255.0, std::chrono::milliseconds(2000), "luma"};
        case UniversalSensorType::Motion:
            return {SensorCategory::OccupancyAndAccess, SensorPayloadKind::BinaryState, false,
                    false, 0.0, 1.0, std::chrono::milliseconds(5000), "bool"};
        case UniversalSensorType::Occupancy:
            return {SensorCategory::OccupancyAndAccess, SensorPayloadKind::IntegerCount, true,
                    false, 0.0, 5000.0, std::chrono::milliseconds(5000), "persons"};
        case UniversalSensorType::Door:
            return {SensorCategory::OccupancyAndAccess, SensorPayloadKind::BinaryState, true,
                    true, 0.0, 1.0, std::chrono::milliseconds(5000), "bool"};
        case UniversalSensorType::Window:
            return {SensorCategory::OccupancyAndAccess, SensorPayloadKind::BinaryState, false,
                    true, 0.0, 1.0, std::chrono::milliseconds(5000), "bool"};
        case UniversalSensorType::Water:
            return {SensorCategory::LifeSafetyActuation, SensorPayloadKind::Scalar, true, false,
                    0.0, 5000.0, std::chrono::milliseconds(5000), "L/min"};
        case UniversalSensorType::Pressure:
            return {SensorCategory::Environmental, SensorPayloadKind::Scalar, true, false,
                    0.0, 2000000.0, std::chrono::milliseconds(5000), "Pa"};
        case UniversalSensorType::Humidity:
            return {SensorCategory::Environmental, SensorPayloadKind::Scalar, false, false,
                    0.0, 100.0, std::chrono::milliseconds(10000), "%RH"};
        case UniversalSensorType::Gas:
            return {SensorCategory::HazardDetection, SensorPayloadKind::Scalar, true, false,
                    0.0, 100000.0, std::chrono::milliseconds(3000), "ppm"};
        case UniversalSensorType::Sprinkler:
            return {SensorCategory::LifeSafetyActuation, SensorPayloadKind::BinaryState, true,
                    true, 0.0, 1.0, std::chrono::milliseconds(3000), "bool"};
        case UniversalSensorType::FireAlarm:
            return {SensorCategory::LifeSafetyActuation, SensorPayloadKind::BinaryState, true,
                    true, 0.0, 1.0, std::chrono::milliseconds(1500), "bool"};
        case UniversalSensorType::ManualSwitch:
            return {SensorCategory::LifeSafetyActuation, SensorPayloadKind::BinaryState, true,
                    false, 0.0, 1.0, std::chrono::milliseconds(2000), "bool"};
        case UniversalSensorType::Power:
            return {SensorCategory::BuildingInfrastructure, SensorPayloadKind::Scalar, true,
                    false, 0.0, 1000000.0, std::chrono::milliseconds(5000), "W"};
        case UniversalSensorType::UPS:
            return {SensorCategory::BuildingInfrastructure, SensorPayloadKind::Scalar, true,
                    false, 0.0, 100.0, std::chrono::milliseconds(5000), "%"};
        case UniversalSensorType::Elevator:
            return {SensorCategory::BuildingInfrastructure, SensorPayloadKind::BinaryState, true,
                    true, 0.0, 1.0, std::chrono::milliseconds(5000), "bool"};
        case UniversalSensorType::HVAC:
            return {SensorCategory::BuildingInfrastructure, SensorPayloadKind::Scalar, true,
                    true, 0.0, 50000.0, std::chrono::milliseconds(5000), "m^3/h"};
        case UniversalSensorType::Ventilation:
            return {SensorCategory::BuildingInfrastructure, SensorPayloadKind::Scalar, true,
                    true, 0.0, 50000.0, std::chrono::milliseconds(5000), "m^3/h"};
        case UniversalSensorType::Unspecified:
            break;
    }
    return {};
}

} // namespace firevision::sensors
