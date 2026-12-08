#include "test_harness.hpp"

#include <vector>

#include "firevision/building_state/sensor_layer.hpp"

namespace {

firevision::building_state::StaticBuildingDigitalModel make_static_dm() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(101U);
    const domain::ids::FloorId f1(1U);
    const geometry::Rectangle fp{
        geometry::Point2D{0.0, 0.0},
        geometry::Size2D{units::Distance(40.0), units::Distance(25.0)}};

    StaticBuildingModel m;
    m.identity.id = b_id;
    m.identity.name = "Sensor Test Building";
    m.identity.classification = BuildingClassification::Commercial;
    m.identity.site = SiteMetadata{"site-01", "10 Main", "Lab", "00000"};
    m.identity.declared_floor_count = 1U;
    m.identity.provenance = ValueProvenance{
        "map-01", ProvenanceKind::SyntheticDemo,
        time::Timestamp(1000ULL, time::ClockDomain::System), 1U};

    m.floors.building_id = b_id;
    m.floors.floors.push_back(FloorModel{f1, b_id, 0, "G", FloorKind::Ground,
                                         units::Distance(0.0), units::Distance(3.5), fp});

    const geometry::Polygon box{{{0.0, 0.0}, {10.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}}};
    m.zones.building_id = b_id;
    m.zones.zones.push_back(ZoneModel{
        domain::ids::ZoneId(1U), b_id, f1, "Zone-G", ZoneClassification::FireCompartment,
        box, {domain::ids::RoomId(10U)}, {}});
    m.rooms.building_id = b_id;
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(10U), f1, domain::ids::ZoneId(1U),
                                      "Lobby", RoomType::Lobby, box, units::Distance(3.5)});
    m.infrastructure.building_id = b_id;
    m.infrastructure.exits.push_back(ExitModel{
        domain::ids::ExitId(501U), f1, "Exit", geometry::Point2D{0.0, 0.0},
        units::Distance(2.0), SpaceRef{SpaceKind::Room, 10U}, true});

    const auto res = StaticBuildingDigitalModelFactory::create(
        m, validation::ValidationContext{"Test", "Static"});
    FV_ASSERT(res.ok());
    return res.value();
}

firevision::building_state::SensorRegistrationRecord make_sensor(
    std::uint64_t id,
    firevision::building_state::SensorType type,
    firevision::building_state::ProvenanceKind prov =
        firevision::building_state::ProvenanceKind::VerifiedFacilityMap) {
    using namespace firevision;
    using namespace firevision::building_state;

    SensorRegistrationRecord rec;
    rec.id = domain::ids::SensorId(id);
    rec.type = type;
    rec.floor_id = domain::ids::FloorId(1U);
    rec.zone_id = domain::ids::ZoneId(1U);
    rec.position = geometry::Point3D{2.0, 3.0, 2.5};
    rec.source_id = "sensor-src-" + std::to_string(id);
    rec.provenance = prov;
    rec.health = SensorHealthStatus::Online;
    rec.calibration = CalibrationMetadata{
        "cal-v1",
        time::Timestamp(10ULL * 1000000000ULL, time::ClockDomain::Steady),
        time::Timestamp(500ULL * 1000000000ULL, time::ClockDomain::Steady),
        1.0, 0.0, true};
    rec.max_reading_age = time::Duration::from_seconds(15);
    return rec;
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const StaticBuildingDigitalModel static_dm = make_static_dm();
    SensorRegistry registry(static_dm);

    // 1. Register all 8 required sensor types.
    const SensorType required_types[] = {
        SensorType::ThermalCamera,     SensorType::RgbCamera,
        SensorType::MmWaveRadar,       SensorType::SmokeDetector,
        SensorType::TemperatureSensor, SensorType::GasSensor,
        SensorType::DoorSensor,        SensorType::MotionSensor};
    for (std::size_t i = 0U; i < 8U; ++i) {
        FV_ASSERT(registry.register_sensor(make_sensor(i + 1U, required_types[i])).ok());
    }
    FV_ASSERT(registry.sensor_count() == 8U);

    // Duplicate ID, unspecified type, and unknown floor/zone rejected.
    FV_ASSERT(registry.register_sensor(make_sensor(1U, SensorType::SmokeDetector)).code ==
              core::ErrorCode::AlreadyExists);
    FV_ASSERT(!registry.register_sensor(make_sensor(99U, SensorType::Unspecified)).ok());
    {
        auto bad_floor = make_sensor(100U, SensorType::GasSensor);
        bad_floor.floor_id = domain::ids::FloorId(999U);
        FV_ASSERT(registry.register_sensor(bad_floor).code == core::ErrorCode::NotFound);
    }

    // Synthetic demo sensor retains Simulated quality label.
    FV_ASSERT(registry.register_sensor(
        make_sensor(50U, SensorType::TemperatureSensor, ProvenanceKind::SyntheticDemo)).ok());

    const time::Timestamp t_now(100ULL * 1000000000ULL, time::ClockDomain::Steady);

    // 2. Valid temperature measurement + duplicate sequence rejection.
    RawSensorMeasurement temp_m;
    temp_m.sensor_id = domain::ids::SensorId(5U);
    temp_m.sequence = 1U;
    temp_m.type = SensorType::TemperatureSensor;
    temp_m.provenance = ProvenanceKind::VerifiedFacilityMap;
    temp_m.quality = ReadingQuality::Valid;
    temp_m.confidence = 0.98;
    temp_m.event_time = time::Timestamp(95ULL * 1000000000ULL, time::ClockDomain::Steady);
    temp_m.receive_time = time::Timestamp(96ULL * 1000000000ULL, time::ClockDomain::Steady);
    temp_m.calibration_version = "cal-v1";
    temp_m.temperature = units::Temperature(345.0);

    const auto ing1 = registry.ingest_measurement(temp_m, t_now);
    FV_ASSERT(ing1.ok());
    FV_ASSERT(ing1.value().quality == ReadingQuality::Valid);
    FV_ASSERT(registry.ingest_measurement(temp_m, t_now).status().code ==
              core::ErrorCode::AlreadyExists);

    // 3. Synthetic sensor reading cannot masquerade as Valid operational truth.
    RawSensorMeasurement sim_m = temp_m;
    sim_m.sensor_id = domain::ids::SensorId(50U);
    const auto ing_sim = registry.ingest_measurement(sim_m, t_now);
    FV_ASSERT(ing_sim.ok());
    FV_ASSERT(ing_sim.value().provenance == ProvenanceKind::SyntheticDemo);
    FV_ASSERT(ing_sim.value().quality == ReadingQuality::Simulated);

    // 4. Stale reading & expired calibration & faulted device health handling.
    {
        RawSensorMeasurement stale_m = temp_m;
        stale_m.sequence = 2U;
        stale_m.receive_time = time::Timestamp(50ULL * 1000000000ULL, time::ClockDomain::Steady);
        const auto res = registry.ingest_measurement(stale_m, t_now);
        FV_ASSERT(res.ok() && res.value().quality == ReadingQuality::Stale);
    }
    {
        RawSensorMeasurement bad_cal = temp_m;
        bad_cal.sequence = 3U;
        bad_cal.calibration_version = "cal-old";
        const auto res = registry.ingest_measurement(bad_cal, t_now);
        FV_ASSERT(res.ok() && res.value().quality == ReadingQuality::CalibrationExpired);
    }
    {
        FV_ASSERT(registry.update_health(domain::ids::SensorId(5U), SensorHealthStatus::Degraded).ok());
        RawSensorMeasurement degraded_m = temp_m;
        degraded_m.sequence = 4U;
        const auto res = registry.ingest_measurement(degraded_m, t_now);
        FV_ASSERT(res.ok() && res.value().quality == ReadingQuality::Suspect);
    }

    // 5. Frame bounds validation (ThermalCamera / MmWaveRadar) & oversized rejection.
    {
        RawSensorMeasurement cam_m;
        cam_m.sensor_id = domain::ids::SensorId(1U);
        cam_m.sequence = 1U;
        cam_m.type = SensorType::ThermalCamera;
        cam_m.provenance = ProvenanceKind::VerifiedFacilityMap;
        cam_m.quality = ReadingQuality::Valid;
        cam_m.confidence = 0.9;
        cam_m.event_time = t_now;
        cam_m.receive_time = t_now;
        cam_m.calibration_version = "cal-v1";
        cam_m.frame_width = 320U;
        cam_m.frame_height = 240U;
        cam_m.frame_payload_bytes = 65536U;
        FV_ASSERT(registry.ingest_measurement(cam_m, t_now).ok());

        cam_m.sequence = 2U;
        cam_m.frame_payload_bytes = kMaxFramePayloadBytes + 1U;
        FV_ASSERT(!registry.ingest_measurement(cam_m, t_now).ok());
    }

    // 6. Serialization round-trip & malformed input rejection.
    RawSensorMeasurementSerializer ser;
    const std::vector<std::uint8_t> bytes = ser.serialize_bytes(ing1.value());
    FV_ASSERT(!bytes.empty());

    RawSensorMeasurement restored;
    FV_ASSERT(ser.deserialize_bytes(bytes, restored));
    FV_ASSERT(restored == ing1.value());

    std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + 12);
    FV_ASSERT(!ser.deserialize_bytes(truncated, restored));

    return 0;
}
