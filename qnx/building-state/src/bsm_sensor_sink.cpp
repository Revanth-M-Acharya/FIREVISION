#include "firevision/building_state/bsm_sensor_sink.hpp"

#include <utility>

namespace firevision::building_state {

namespace {

SensorType map_sensor_type(sensors::UniversalSensorType t) noexcept {
    switch (t) {
        case sensors::UniversalSensorType::Smoke: return SensorType::SmokeDetector;
        case sensors::UniversalSensorType::Temperature:
        case sensors::UniversalSensorType::Heat:
        case sensors::UniversalSensorType::Pressure:
        case sensors::UniversalSensorType::Humidity:
        case sensors::UniversalSensorType::Water:
        case sensors::UniversalSensorType::Power:
        case sensors::UniversalSensorType::UPS:
        case sensors::UniversalSensorType::HVAC:
        case sensors::UniversalSensorType::Ventilation: return SensorType::TemperatureSensor;
        case sensors::UniversalSensorType::CO:
        case sensors::UniversalSensorType::CO2:
        case sensors::UniversalSensorType::Gas: return SensorType::GasSensor;
        case sensors::UniversalSensorType::ThermalCamera: return SensorType::ThermalCamera;
        case sensors::UniversalSensorType::RgbCamera: return SensorType::RgbCamera;
        case sensors::UniversalSensorType::Radar: return SensorType::MmWaveRadar;
        case sensors::UniversalSensorType::Door:
        case sensors::UniversalSensorType::Window:
        case sensors::UniversalSensorType::Elevator: return SensorType::DoorSensor;
        case sensors::UniversalSensorType::Motion:
        case sensors::UniversalSensorType::Occupancy:
        case sensors::UniversalSensorType::Flame:
        case sensors::UniversalSensorType::Sprinkler:
        case sensors::UniversalSensorType::FireAlarm:
        case sensors::UniversalSensorType::ManualSwitch: return SensorType::MotionSensor;
        case sensors::UniversalSensorType::Unspecified: return SensorType::Unspecified;
    }
    return SensorType::Unspecified;
}

SensorHealthStatus map_health(sensors::SensorHealth h) noexcept {
    switch (h) {
        case sensors::SensorHealth::Healthy: return SensorHealthStatus::Online;
        case sensors::SensorHealth::Degraded: return SensorHealthStatus::Degraded;
        case sensors::SensorHealth::Offline: return SensorHealthStatus::Offline;
        case sensors::SensorHealth::Faulted:
        case sensors::SensorHealth::Tampered: return SensorHealthStatus::Faulted;
        case sensors::SensorHealth::Uncalibrated: return SensorHealthStatus::Uncalibrated;
        case sensors::SensorHealth::Unknown: return SensorHealthStatus::Unknown;
    }
    return SensorHealthStatus::Unknown;
}

ReadingQuality map_quality(sensors::SensorDataQuality q) noexcept {
    switch (q) {
        case sensors::SensorDataQuality::Good: return ReadingQuality::Valid;
        case sensors::SensorDataQuality::Suspect: return ReadingQuality::Suspect;
        case sensors::SensorDataQuality::OutOfRange: return ReadingQuality::OutOfRange;
        case sensors::SensorDataQuality::CalibrationExpired: return ReadingQuality::CalibrationExpired;
        case sensors::SensorDataQuality::Stale: return ReadingQuality::Stale;
        case sensors::SensorDataQuality::Simulated: return ReadingQuality::Simulated;
        case sensors::SensorDataQuality::Unknown: return ReadingQuality::Unknown;
    }
    return ReadingQuality::Unknown;
}

} // namespace

BsmDigitalTwinSensorSink::BsmDigitalTwinSensorSink(WorldStateManager& world_manager,
                                                   std::string sink_id)
    : world_manager_(world_manager), sink_id_(std::move(sink_id)) {}

core::Status BsmDigitalTwinSensorSink::ensure_registered_locked(const sensors::SensorEvent& ev) {
    if (known_sensors_.count(ev.sensor_id) != 0U) {
        return core::Status::success();
    }
    SensorRegistrationRecord rec;
    rec.id = ev.sensor_id;
    rec.type = map_sensor_type(ev.sensor_type);
    rec.floor_id = ev.building_mapping.floor_id;
    rec.zone_id = ev.building_mapping.zone_id;
    rec.position = ev.location.position;
    rec.source_id = ev.source_instance.empty() ? sink_id_ : ev.source_instance;
    rec.provenance = (ev.sample.has_value() && ev.sample->simulated)
                         ? ProvenanceKind::SyntheticDemo
                         : ProvenanceKind::VerifiedFacilityMap;
    rec.health = map_health(ev.health);
    if (rec.health == SensorHealthStatus::Unknown) {
        rec.health = SensorHealthStatus::Online;
    }
    const time::Timestamp base_ts =
        ev.event_time.nanoseconds() > 0U
            ? ev.event_time
            : time::Timestamp(1000ULL, time::ClockDomain::Steady);
    rec.calibration.calibration_version =
        (ev.sample.has_value() && !ev.sample->calibration_id.empty())
            ? ev.sample->calibration_id
            : std::string("cal-default-v1");
    rec.calibration.calibrated_at = base_ts;
    rec.calibration.expires_at =
        time::Timestamp(base_ts.nanoseconds() + 31536000000000000ULL, base_ts.domain());
    rec.calibration.valid = true;
    rec.max_reading_age = time::Duration::from_seconds(60);

    const core::Status st =
        world_manager_.register_sensor(UpdateEnvelope{sink_id_, next_env_seq_++}, rec);
    if (st.ok() || st.code == core::ErrorCode::AlreadyExists) {
        known_sensors_.insert(ev.sensor_id);
        return core::Status::success();
    }
    return st;
}

core::Status BsmDigitalTwinSensorSink::on_twin_sensor_event(const sensors::SensorEvent& ev) {
    std::lock_guard<std::mutex> lock(mutex_);
    core::Status res = core::Status::success();

    switch (ev.kind) {
        case sensors::SensorEventKind::SensorRegistered:
            res = ensure_registered_locked(ev);
            break;

        case sensors::SensorEventKind::HealthChanged:
        case sensors::SensorEventKind::WatchdogExpired:
            res = ensure_registered_locked(ev);
            if (res.ok()) {
                res = world_manager_.update_sensor_health(
                    UpdateEnvelope{sink_id_, next_env_seq_++}, ev.sensor_id, map_health(ev.health));
            }
            break;

        case sensors::SensorEventKind::SampleReceived:
        case sensors::SensorEventKind::ThresholdAlert: {
            if (!ev.sample.has_value()) {
                break;
            }
            res = ensure_registered_locked(ev);
            if (!res.ok()) {
                break;
            }
            const auto& smp = *ev.sample;
            RawSensorMeasurement m;
            m.sensor_id = ev.sensor_id;
            m.sequence = smp.sequence;
            m.type = map_sensor_type(ev.sensor_type);
            m.provenance =
                smp.simulated ? ProvenanceKind::SyntheticDemo : ProvenanceKind::VerifiedFacilityMap;
            m.quality = map_quality(smp.quality);
            m.confidence = smp.confidence;
            m.event_time = smp.event_time;
            m.receive_time = smp.receive_time.nanoseconds() > 0U ? smp.receive_time : smp.event_time;
            m.calibration_version =
                smp.calibration_id.empty() ? std::string("cal-default-v1") : smp.calibration_id;
            if (ev.sensor_type == sensors::UniversalSensorType::Smoke) {
                m.smoke_density = units::SmokeDensity(smp.calibrated_value);
            } else if (ev.sensor_type == sensors::UniversalSensorType::Temperature ||
                       ev.sensor_type == sensors::UniversalSensorType::Heat) {
                m.temperature = units::Temperature(smp.calibrated_value);
            } else if (ev.sensor_type == sensors::UniversalSensorType::CO ||
                       ev.sensor_type == sensors::UniversalSensorType::CO2 ||
                       ev.sensor_type == sensors::UniversalSensorType::Gas) {
                m.gas_concentration = units::GasConcentration(smp.calibrated_value);
            }
            m.binary_state = smp.binary_state;
            if (m.type == SensorType::ThermalCamera || m.type == SensorType::RgbCamera ||
                m.type == SensorType::MmWaveRadar) {
                m.frame_width = smp.frame_width > 0U ? smp.frame_width : 64U;
                m.frame_height = smp.frame_height > 0U ? smp.frame_height : 48U;
                m.frame_payload_bytes =
                    (smp.frame_payload_bytes > 0U && smp.frame_payload_bytes <= kMaxFramePayloadBytes)
                        ? smp.frame_payload_bytes
                        : 256U;
            }
            const auto ing_res = world_manager_.ingest_sensor_measurement(
                UpdateEnvelope{sink_id_, next_env_seq_++}, m);
            res = ing_res.status();
            break;
        }

        case sensors::SensorEventKind::LifecycleChanged:
        case sensors::SensorEventKind::CalibrationChanged:
        case sensors::SensorEventKind::SensorRemoved:
            break;
    }

    if (res.ok()) {
        applied_count_.fetch_add(1U, std::memory_order_relaxed);
    } else {
        failed_count_.fetch_add(1U, std::memory_order_relaxed);
    }
    return res;
}

std::uint64_t BsmDigitalTwinSensorSink::applied_count() const noexcept {
    return applied_count_.load(std::memory_order_relaxed);
}

std::uint64_t BsmDigitalTwinSensorSink::failed_count() const noexcept {
    return failed_count_.load(std::memory_order_relaxed);
}

} // namespace firevision::building_state
