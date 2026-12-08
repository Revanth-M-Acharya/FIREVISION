#include "firevision/building_state/sensor_layer.hpp"

#include <cmath>

#include "binary_codec_helpers.hpp"

namespace firevision::building_state {

namespace {

const char* sensor_type_name(SensorType t) noexcept {
    switch (t) {
        case SensorType::ThermalCamera:
            return "thermal_camera";
        case SensorType::RgbCamera:
            return "rgb_camera";
        case SensorType::MmWaveRadar:
            return "mmwave_radar";
        case SensorType::SmokeDetector:
            return "smoke_detector";
        case SensorType::TemperatureSensor:
            return "temperature_sensor";
        case SensorType::GasSensor:
            return "gas_sensor";
        case SensorType::DoorSensor:
            return "door_sensor";
        case SensorType::MotionSensor:
            return "motion_sensor";
        case SensorType::Unspecified:
            return "unspecified";
    }
    return "unknown";
}

bool is_finite_point3d(const geometry::Point3D& pt) noexcept {
    return std::isfinite(pt.x) && std::isfinite(pt.y) && std::isfinite(pt.z);
}

bool is_valid_confidence(double c) noexcept {
    return std::isfinite(c) && c >= 0.0 && c <= 1.0;
}

bool has_floor(const StaticBuildingModel& m, domain::ids::FloorId id) {
    for (const auto& f : m.floors.floors) {
        if (f.id == id) {
            return true;
        }
    }
    return false;
}

bool has_zone(const StaticBuildingModel& m, domain::ids::ZoneId id) {
    for (const auto& z : m.zones.zones) {
        if (z.id == id) {
            return true;
        }
    }
    return false;
}

bool is_frame_sensor(SensorType t) noexcept {
    return t == SensorType::ThermalCamera || t == SensorType::RgbCamera ||
           t == SensorType::MmWaveRadar;
}

} // namespace

domain::Sensor SensorRegistrationRecord::to_domain_sensor() const {
    return domain::Sensor{
        id, zone_id, domain::Coordinate3D{position.x, position.y, position.z},
        sensor_type_name(type), health == SensorHealthStatus::Online};
}

SensorRegistry::SensorRegistry(const StaticBuildingDigitalModel& static_model)
    : static_model_(static_model) {}

core::Status SensorRegistry::register_sensor(const SensorRegistrationRecord& record) {
    if (!record.id.is_valid() || record.type == SensorType::Unspecified ||
        record.provenance == ProvenanceKind::Unspecified ||
        record.source_id.empty() || record.source_id.size() > kMaxSensorStringBytes ||
        record.calibration.calibration_version.empty() ||
        record.calibration.calibration_version.size() > kMaxSensorStringBytes ||
        !std::isfinite(record.calibration.scale_factor) ||
        !std::isfinite(record.calibration.offset) ||
        !is_finite_point3d(record.position) ||
        record.max_reading_age.nanoseconds() <= 0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Invalid SensorRegistrationRecord fields");
    }

    if (!has_floor(static_model_.model(), record.floor_id) ||
        (record.zone_id.is_valid() && !has_zone(static_model_.model(), record.zone_id))) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "Sensor references unknown FloorId or ZoneId");
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (sensors_.size() >= kMaxRegisteredSensors) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "SensorRegistry capacity reached");
    }
    if (sensors_.find(record.id) != sensors_.end()) {
        return core::Status::failure(core::ErrorCode::AlreadyExists,
                                     "Duplicate SensorId in SensorRegistry");
    }
    sensors_[record.id] = record;
    return core::Status::success();
}

core::Status SensorRegistry::update_health(domain::ids::SensorId sensor_id,
                                           SensorHealthStatus new_health) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = sensors_.find(sensor_id);
    if (it == sensors_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Unknown SensorId");
    }
    it->second.health = new_health;
    return core::Status::success();
}

core::Status SensorRegistry::restore_sensors(const std::vector<SensorRegistrationRecord>& records) {
    if (records.size() > kMaxRegisteredSensors) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Restored sensor count exceeds capacity");
    }
    std::map<domain::ids::SensorId, SensorRegistrationRecord> next_sensors;
    for (const auto& r : records) {
        if (!r.id.is_valid() || r.type == SensorType::Unspecified ||
            !has_floor(static_model_.model(), r.floor_id)) {
            return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                         "Invalid sensor record on restore");
        }
        next_sensors[r.id] = r;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    sensors_ = std::move(next_sensors);
    seen_sequences_.clear();
    measurements_.clear();
    return core::Status::success();
}

core::Result<RawSensorMeasurement> SensorRegistry::ingest_measurement(
    RawSensorMeasurement measurement,
    const time::Timestamp& now) {
    const RawSensorMeasurementValidator validator;
    const auto rep = validator.validate(
        measurement, validation::ValidationContext{"SensorRegistry", "RawSensorMeasurement"});
    if (!rep.is_valid()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "RawSensorMeasurement failed contract validation");
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = sensors_.find(measurement.sensor_id);
    if (it == sensors_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Unregistered SensorId");
    }

    const SensorRegistrationRecord& reg = it->second;
    if (reg.type != measurement.type) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Measurement SensorType does not match registered sensor");
    }

    const auto seq_key = std::make_pair(measurement.sensor_id, measurement.sequence);
    if (seen_sequences_.count(seq_key) != 0U) {
        return core::Status::failure(core::ErrorCode::AlreadyExists,
                                     "Duplicate (sensor_id, sequence) measurement rejected");
    }

    // Preserve synthetic provenance and degrade reading quality explicitly on stale/uncalibrated/faulted state.
    if (reg.provenance == ProvenanceKind::SyntheticDemo ||
        measurement.provenance == ProvenanceKind::SyntheticDemo) {
        measurement.provenance = ProvenanceKind::SyntheticDemo;
        if (measurement.quality == ReadingQuality::Valid) {
            measurement.quality = ReadingQuality::Simulated;
        }
    }
    if (reg.calibration.is_expired_at(now) ||
        reg.calibration.calibration_version != measurement.calibration_version) {
        measurement.quality = ReadingQuality::CalibrationExpired;
    } else if (now.elapsed_since(measurement.receive_time) > reg.max_reading_age) {
        measurement.quality = ReadingQuality::Stale;
    } else if (reg.health == SensorHealthStatus::Faulted ||
               reg.health == SensorHealthStatus::Offline ||
               reg.health == SensorHealthStatus::Degraded) {
        measurement.quality = ReadingQuality::Suspect;
    }

    seen_sequences_.insert(seq_key);
    if (measurements_.size() >= kMaxStoredMeasurements) {
        const auto& evicted = measurements_.front();
        seen_sequences_.erase(std::make_pair(evicted.sensor_id, evicted.sequence));
        measurements_.pop_front();
    }
    measurements_.push_back(measurement);
    return measurement;
}

core::Result<SensorRegistrationRecord> SensorRegistry::get_sensor(
    domain::ids::SensorId sensor_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = sensors_.find(sensor_id);
    if (it == sensors_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "SensorId not registered");
    }
    return it->second;
}

std::vector<SensorRegistrationRecord> SensorRegistry::list_sensors() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<SensorRegistrationRecord> out;
    out.reserve(sensors_.size());
    for (const auto& [id, rec] : sensors_) {
        out.push_back(rec);
    }
    return out;
}

std::vector<RawSensorMeasurement> SensorRegistry::recent_measurements() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return {measurements_.begin(), measurements_.end()};
}

std::size_t SensorRegistry::sensor_count() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return sensors_.size();
}

void RawSensorMeasurementValidator::add_rule(
    const validation::ValidationRule<RawSensorMeasurement>& rule) {
    custom_rules_.push_back(&rule);
}

validation::ValidationReport RawSensorMeasurementValidator::validate(
    const RawSensorMeasurement& subject,
    const validation::ValidationContext& context) const {
    validation::ValidationReport report;

    report.add(validation::ValidationResult{
        subject.sensor_id.is_valid(), "SensorIdValid",
        subject.sensor_id.is_valid() ? "ok" : "sensor_id must be valid"});

    report.add(validation::ValidationResult{
        subject.type != SensorType::Unspecified, "SensorTypeSpecified",
        subject.type != SensorType::Unspecified ? "ok" : "SensorType must be specified"});

    report.add(validation::ValidationResult{
        subject.provenance != ProvenanceKind::Unspecified, "ProvenanceSpecified",
        subject.provenance != ProvenanceKind::Unspecified ? "ok" : "ProvenanceKind must be specified"});

    report.add(validation::ValidationResult{
        is_valid_confidence(subject.confidence), "ConfidenceInRange",
        is_valid_confidence(subject.confidence) ? "ok" : "confidence must be in [0.0, 1.0]"});

    const bool cal_ok = !subject.calibration_version.empty() &&
                        subject.calibration_version.size() <= kMaxSensorStringBytes;
    report.add(validation::ValidationResult{
        cal_ok, "CalibrationVersionValid",
        cal_ok ? "ok" : "calibration_version must be non-empty and <= 64 bytes"});

    const bool scalars_finite = std::isfinite(subject.temperature.value()) &&
                                std::isfinite(subject.smoke_density.value()) &&
                                std::isfinite(subject.gas_concentration.value()) &&
                                subject.temperature.value() >= 0.0 &&
                                subject.smoke_density.value() >= 0.0 &&
                                subject.gas_concentration.value() >= 0.0;
    report.add(validation::ValidationResult{
        scalars_finite, "PhysicalScalarsFiniteAndNonNegative",
        scalars_finite ? "ok" : "Physical sensor scalars must be finite and >= 0"});

    const bool frame_ok =
        subject.frame_payload_bytes <= kMaxFramePayloadBytes &&
        (!is_frame_sensor(subject.type) ||
         (subject.frame_width > 0U && subject.frame_height > 0U &&
          subject.frame_payload_bytes > 0U));
    report.add(validation::ValidationResult{
        frame_ok, "FrameBoundsValid",
        frame_ok ? "ok" : "Frame metadata invalid or exceeds kMaxFramePayloadBytes"});

    for (const auto* rule : custom_rules_) {
        if (rule != nullptr) {
            report.add(rule->evaluate(subject, context));
        }
    }

    return report;
}

std::vector<std::uint8_t> RawSensorMeasurementSerializer::serialize_bytes(
    const serialization::Serializable& obj) const {
    const auto* m = dynamic_cast<const RawSensorMeasurement*>(&obj);
    if (m == nullptr || m->frame_payload_bytes > kMaxFramePayloadBytes) {
        return {};
    }

    std::vector<std::uint8_t> out;
    out.reserve(256U);

    detail::append_pod(out, kSensorLayerMagic);
    const auto ver = m->schema_version();
    detail::append_pod(out, ver.major);
    detail::append_pod(out, ver.minor);
    detail::append_pod(out, ver.patch);

    detail::append_pod(out, m->sensor_id.value());
    detail::append_pod(out, m->sequence);
    detail::append_pod(out, static_cast<std::uint8_t>(m->type));
    detail::append_pod(out, static_cast<std::uint8_t>(m->provenance));
    detail::append_pod(out, static_cast<std::uint8_t>(m->quality));
    detail::append_pod(out, m->confidence);
    detail::append_pod(out, m->event_time.nanoseconds());
    detail::append_pod(out, static_cast<std::uint8_t>(m->event_time.domain()));
    detail::append_pod(out, m->receive_time.nanoseconds());
    detail::append_pod(out, static_cast<std::uint8_t>(m->receive_time.domain()));

    if (!detail::append_bounded_string(out, m->calibration_version, kMaxSensorStringBytes)) {
        return {};
    }

    detail::append_pod(out, m->temperature.value());
    detail::append_pod(out, m->smoke_density.value());
    detail::append_pod(out, m->gas_concentration.value());
    detail::append_pod(out, static_cast<std::uint8_t>(m->binary_state ? 1U : 0U));
    detail::append_pod(out, m->frame_width);
    detail::append_pod(out, m->frame_height);
    detail::append_pod(out, m->frame_payload_bytes);

    return out;
}

bool RawSensorMeasurementSerializer::deserialize_bytes(const std::vector<std::uint8_t>& data,
                                                       serialization::Serializable& out_obj) const {
    auto* m = dynamic_cast<RawSensorMeasurement*>(&out_obj);
    if (m == nullptr) {
        return false;
    }

    std::size_t offset = 0U;
    std::uint32_t magic = 0U;
    serialization::ContractVersion ver{};
    if (!detail::read_pod(data, offset, magic) || magic != kSensorLayerMagic) {
        return false;
    }
    if (!detail::read_pod(data, offset, ver.major) ||
        !detail::read_pod(data, offset, ver.minor) ||
        !detail::read_pod(data, offset, ver.patch) ||
        !ver.is_forward_compatible_with(kSensorLayerContractVersion)) {
        return false;
    }

    RawSensorMeasurement parsed;
    std::uint64_t sid = 0U;
    std::uint8_t type_raw = 0U;
    std::uint8_t prov_raw = 0U;
    std::uint8_t qual_raw = 0U;
    std::uint64_t ev_ns = 0U;
    std::uint8_t ev_dom = 0U;
    std::uint64_t rx_ns = 0U;
    std::uint8_t rx_dom = 0U;
    double temp = 0.0;
    double smoke = 0.0;
    double gas = 0.0;
    std::uint8_t bin = 0U;

    if (!detail::read_pod(data, offset, sid) || !detail::read_pod(data, offset, parsed.sequence) ||
        !detail::read_pod(data, offset, type_raw) ||
        type_raw > static_cast<std::uint8_t>(SensorType::MotionSensor) ||
        !detail::read_pod(data, offset, prov_raw) ||
        prov_raw > static_cast<std::uint8_t>(ProvenanceKind::SyntheticDemo) ||
        !detail::read_pod(data, offset, qual_raw) ||
        qual_raw > static_cast<std::uint8_t>(ReadingQuality::Simulated) ||
        !detail::read_pod(data, offset, parsed.confidence) ||
        !detail::read_pod(data, offset, ev_ns) || !detail::read_pod(data, offset, ev_dom) ||
        ev_dom > static_cast<std::uint8_t>(time::ClockDomain::System) ||
        !detail::read_pod(data, offset, rx_ns) || !detail::read_pod(data, offset, rx_dom) ||
        rx_dom > static_cast<std::uint8_t>(time::ClockDomain::System) ||
        !detail::read_bounded_string(data, offset, parsed.calibration_version, kMaxSensorStringBytes) ||
        !detail::read_pod(data, offset, temp) || !detail::read_pod(data, offset, smoke) ||
        !detail::read_pod(data, offset, gas) || !detail::read_pod(data, offset, bin) ||
        !detail::read_pod(data, offset, parsed.frame_width) ||
        !detail::read_pod(data, offset, parsed.frame_height) ||
        !detail::read_pod(data, offset, parsed.frame_payload_bytes) ||
        parsed.frame_payload_bytes > kMaxFramePayloadBytes) {
        return false;
    }

    parsed.sensor_id = domain::ids::SensorId(sid);
    parsed.type = static_cast<SensorType>(type_raw);
    parsed.provenance = static_cast<ProvenanceKind>(prov_raw);
    parsed.quality = static_cast<ReadingQuality>(qual_raw);
    parsed.event_time = time::Timestamp(ev_ns, static_cast<time::ClockDomain>(ev_dom));
    parsed.receive_time = time::Timestamp(rx_ns, static_cast<time::ClockDomain>(rx_dom));
    parsed.temperature = units::Temperature(temp);
    parsed.smoke_density = units::SmokeDensity(smoke);
    parsed.gas_concentration = units::GasConcentration(gas);
    parsed.binary_state = (bin != 0U);

    if (ver.minor == kSensorLayerContractVersion.minor && offset != data.size()) {
        return false;
    }

    *m = std::move(parsed);
    return true;
}

} // namespace firevision::building_state
