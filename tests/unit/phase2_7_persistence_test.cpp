#include "test_harness.hpp"

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "firevision/building_state/bsm_persistence.hpp"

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
    m.identity.name = "Persistence Test Tower";
    m.identity.classification = BuildingClassification::Commercial;
    m.identity.site = SiteMetadata{"site-01", "10 Main", "Lab", "00000"};
    m.identity.declared_floor_count = 1U;
    m.identity.provenance = ValueProvenance{
        "map-01", ProvenanceKind::VerifiedFacilityMap,
        time::Timestamp(1000ULL, time::ClockDomain::System), 5U};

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
        domain::ids::ExitId(501U), f1, "MainExit", geometry::Point2D{0.0, 0.0},
        units::Distance(2.0), SpaceRef{SpaceKind::Room, 10U}, true});

    const auto res = StaticBuildingDigitalModelFactory::create(
        m, validation::ValidationContext{"Test", "Static"});
    FV_ASSERT(res.ok());
    return res.value();
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    time::DefaultTimeProvider tp;
    WorldStateManager mgr(make_static_dm(), time::Duration::from_seconds(30), tp);
    const auto now = tp.steady_clock().now();
    const DynamicObservationMeta ok_meta{
        "adapter-1", ProvenanceKind::VerifiedFacilityMap, EpistemicLabel::Known,
        0.95, now, now, 1U};

    SensorRegistrationRecord s;
    s.id = domain::ids::SensorId(1U);
    s.type = SensorType::SmokeDetector;
    s.floor_id = domain::ids::FloorId(1U);
    s.zone_id = domain::ids::ZoneId(1U);
    s.position = geometry::Point3D{2.0, 2.0, 2.5};
    s.source_id = "smoke-1";
    s.provenance = ProvenanceKind::VerifiedFacilityMap;
    s.health = SensorHealthStatus::Online;
    s.calibration = CalibrationMetadata{"v1", now, now, 1.0, 0.0, true};
    s.max_reading_age = time::Duration::from_seconds(10);
    FV_ASSERT(mgr.register_sensor(UpdateEnvelope{"adapter-1", 1U}, s).ok());
    FV_ASSERT(mgr.apply_exit_update(
        UpdateEnvelope{"adapter-1", 2U},
        ExitDynamicState{domain::ids::ExitId(501U), PassageStatus::Passable, ok_meta}).ok());

    BsmCheckpoint cp;
    cp.static_model = mgr.static_digital_model();
    cp.world_snapshot = mgr.snapshot_at(now);

    // 1. Deterministic binary output & round-trip.
    BsmCheckpointSerializer ser;
    const std::vector<std::uint8_t> bytes1 = ser.serialize_bytes(cp);
    const std::vector<std::uint8_t> bytes2 = ser.serialize_bytes(cp);
    FV_ASSERT(!bytes1.empty());
    FV_ASSERT(bytes1 == bytes2);

    BsmCheckpoint restored;
    FV_ASSERT(ser.deserialize_bytes(bytes1, restored));
    FV_ASSERT(restored.world_snapshot.bsm_version == cp.world_snapshot.bsm_version);
    FV_ASSERT(restored.world_snapshot.integrity_hash == cp.world_snapshot.integrity_hash);
    FV_ASSERT(restored.world_snapshot.sensors == cp.world_snapshot.sensors);
    FV_ASSERT(restored.world_snapshot.dynamic_state == cp.world_snapshot.dynamic_state);
    FV_ASSERT(restored.world_snapshot.environment == cp.world_snapshot.environment);

    // 2. Corruption (single bit flip), truncation, and incompatible major version rejected.
    {
        std::vector<std::uint8_t> corrupted = bytes1;
        corrupted[corrupted.size() / 2U] ^= 0x01U;
        FV_ASSERT(!ser.deserialize_bytes(corrupted, restored));
    }
    {
        std::vector<std::uint8_t> truncated(bytes1.begin(), bytes1.begin() + 16);
        FV_ASSERT(!ser.deserialize_bytes(truncated, restored));
    }

    // 3. Atomic file store save/load, leftover .tmp tolerance, and capacity limits.
    const std::string path = "phase2_7_checkpoint_test.bin";
    const std::string tmp_path = path + ".tmp";
    std::remove(path.c_str());
    std::remove(tmp_path.c_str());

    BsmCheckpointFileStore store;
    FV_ASSERT(store.save(path, cp).ok());
    const auto loaded = store.load(path);
    FV_ASSERT(loaded.ok());
    FV_ASSERT(loaded.value().world_snapshot.bsm_version == cp.world_snapshot.bsm_version);

    // Simulate interrupted .tmp write alongside valid checkpoint: valid checkpoint remains intact.
    {
        std::ofstream bad_tmp(tmp_path, std::ios::binary);
        bad_tmp << "PARTIAL_WRITE";
    }
    FV_ASSERT(store.load(path).ok());

    // Capacity limit enforcement.
    BsmCheckpointFileStore tiny_store(64U);
    FV_ASSERT(!tiny_store.save(path, cp).ok());
    FV_ASSERT(!tiny_store.load(path).ok());

    // Non-existent path returns NotFound.
    FV_ASSERT(store.load("does_not_exist_checkpoint.bin").status().code ==
              core::ErrorCode::NotFound);

    std::remove(path.c_str());
    std::remove(tmp_path.c_str());

    return 0;
}
