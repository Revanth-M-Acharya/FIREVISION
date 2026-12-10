#include "test_harness.hpp"

#include <cstdio>
#include <memory>
#include <string>

#include "firevision/building_state/building_state_engine.hpp"
#include "firevision/services/building_state_service.hpp"

namespace {

class TestOnlyNoopIpcServer final : public firevision::ipc::IIpcServer {
public:
    firevision::core::Status start(const std::string& /*attach_name*/) override {
        active = true;
        return firevision::core::Status::success();
    }
    firevision::core::Status poll_once(firevision::ipc::RawMessageHandler /*handler*/,
                                       std::uint32_t /*timeout_ms*/) override {
        return firevision::core::Status::failure(firevision::core::ErrorCode::Timeout, "empty");
    }
    void stop() noexcept override { active = false; }
    bool is_active() const noexcept override { return active; }
    bool active{false};
};

firevision::building_state::StaticBuildingModel make_synthetic_building() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(900U);
    const domain::ids::FloorId f1(1U);
    const domain::ids::FloorId f2(2U);
    const geometry::Rectangle fp{
        geometry::Point2D{0.0, 0.0},
        geometry::Size2D{units::Distance(50.0), units::Distance(30.0)}};

    StaticBuildingModel m;
    m.identity.id = b_id;
    m.identity.name = "Synthetic E2E Facility";
    m.identity.classification = BuildingClassification::Institutional;
    m.identity.site = SiteMetadata{"site-e2e", "1 Demo Way", "LabCity", "00000"};
    m.identity.declared_floor_count = 2U;
    m.identity.provenance = ValueProvenance{
        "synthetic-map-v2", ProvenanceKind::SyntheticDemo,
        time::Timestamp(1000ULL, time::ClockDomain::System), 2U};

    m.floors.building_id = b_id;
    m.floors.floors.push_back(FloorModel{f1, b_id, 0, "G", FloorKind::Ground,
                                         units::Distance(0.0), units::Distance(4.0), fp});
    m.floors.floors.push_back(FloorModel{f2, b_id, 1, "1", FloorKind::Standard,
                                         units::Distance(4.0), units::Distance(3.5), fp});

    const geometry::Polygon box{{{0.0, 0.0}, {12.0, 0.0}, {12.0, 10.0}, {0.0, 10.0}}};
    m.zones.building_id = b_id;
    m.zones.zones.push_back(ZoneModel{
        domain::ids::ZoneId(10U), b_id, f1, "Zone-G", ZoneClassification::FireCompartment,
        box, {domain::ids::RoomId(101U)}, {}});

    m.rooms.building_id = b_id;
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(101U), f1, domain::ids::ZoneId(10U),
                                      "Lobby", RoomType::Lobby, box, units::Distance(3.8)});
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(102U), f2, domain::ids::ZoneId(0U),
                                      "Lab", RoomType::Office, box, units::Distance(3.2)});

    m.infrastructure.building_id = b_id;
    m.infrastructure.staircases.push_back(StaircaseModel{
        domain::ids::StairId(301U), b_id, "CoreStair",
        geometry::Point2D{15.0, 5.0}, units::Distance(1.8), {f1, f2}, true});
    m.infrastructure.exits.push_back(ExitModel{
        domain::ids::ExitId(501U), f1, "MainExit",
        geometry::Point2D{6.0, 0.0}, units::Distance(2.2),
        SpaceRef{SpaceKind::Room, 101U}, true});
    m.infrastructure.doors.push_back(DoorModel{
        DoorId(601U), f1, "Lobby-Stair",
        geometry::Point2D{12.0, 5.0}, units::Distance(1.1),
        SpaceRef{SpaceKind::Room, 101U}, SpaceRef{SpaceKind::Staircase, 301U}, true});

    return m;
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const auto cfg_loc = config::ConfigLocator::find();
    FV_ASSERT(cfg_loc.ok());
    const std::string dev_cfg = cfg_loc.value().string();
    const std::string cp_path = "phase2_8_e2e_checkpoint.bin";
    std::remove(cp_path.c_str());

    // 1. Start BuildingStateService and load validated StaticBuildingModel.
    services::BuildingStateService svc;
    FV_ASSERT(svc.start(dev_cfg, std::make_unique<TestOnlyNoopIpcServer>()).ok());
    FV_ASSERT(svc.load_static_model(make_synthetic_building()).ok());
    auto* mgr = svc.world_manager();
    FV_ASSERT(mgr != nullptr);

    const time::DefaultTimeProvider tp;
    const auto now = tp.steady_clock().now();
    const DynamicObservationMeta sim_meta{
        "dis-sim-01", ProvenanceKind::SyntheticDemo, EpistemicLabel::Known,
        0.9, now, now, 1U};

    // 2. Register synthetic sensor, ingest reading, update dynamic & environment state.
    SensorRegistrationRecord smoke_sensor;
    smoke_sensor.id = domain::ids::SensorId(1U);
    smoke_sensor.type = SensorType::SmokeDetector;
    smoke_sensor.floor_id = domain::ids::FloorId(1U);
    smoke_sensor.zone_id = domain::ids::ZoneId(10U);
    smoke_sensor.position = geometry::Point3D{4.0, 5.0, 3.0};
    smoke_sensor.source_id = "dis-smoke-1";
    smoke_sensor.provenance = ProvenanceKind::SyntheticDemo;
    smoke_sensor.health = SensorHealthStatus::Online;
    smoke_sensor.calibration = CalibrationMetadata{
        "cal-v1", now, time::Timestamp(now.nanoseconds() + 60000000000ULL, time::ClockDomain::Steady),
        1.0, 0.0, true};
    smoke_sensor.max_reading_age = time::Duration::from_seconds(30);
    FV_ASSERT(mgr->register_sensor(UpdateEnvelope{"dis-sim-01", 1U}, smoke_sensor).ok());

    RawSensorMeasurement meas;
    meas.sensor_id = domain::ids::SensorId(1U);
    meas.sequence = 1U;
    meas.type = SensorType::SmokeDetector;
    meas.provenance = ProvenanceKind::SyntheticDemo;
    meas.quality = ReadingQuality::Valid;
    meas.confidence = 0.88;
    meas.event_time = now;
    meas.receive_time = now;
    meas.calibration_version = "cal-v1";
    meas.smoke_density = units::SmokeDensity(0.35);
    const auto ing_res = mgr->ingest_sensor_measurement(UpdateEnvelope{"dis-sim-01", 2U}, meas);
    FV_ASSERT(ing_res.ok() && ing_res.value().quality == ReadingQuality::Simulated);

    FV_ASSERT(mgr->apply_exit_update(
        UpdateEnvelope{"dis-sim-01", 3U},
        ExitDynamicState{domain::ids::ExitId(501U), PassageStatus::Passable, sim_meta}).ok());
    FV_ASSERT(mgr->apply_occupant_update(
        UpdateEnvelope{"dis-sim-01", 4U},
        OccupantDynamicState{domain::ids::OccupantId(1U), domain::ids::FloorId(1U),
                             domain::ids::ZoneId(10U), {3.0, 3.0, 0.0}, 3U, false, sim_meta}).ok());

    HazardRegion hr;
    hr.id = domain::ids::HazardId(801U);
    hr.floor_id = domain::ids::FloorId(1U);
    hr.zone_id = domain::ids::ZoneId(10U);
    hr.category = HazardCategory::Smoke;
    hr.source_kind = EnvironmentSourceKind::Simulated;
    hr.footprint = geometry::Polygon{{{1.0, 1.0}, {6.0, 1.0}, {6.0, 6.0}, {1.0, 6.0}}};
    hr.intensity = 0.45;
    hr.meta = sim_meta;
    FV_ASSERT(mgr->update_hazard_region(UpdateEnvelope{"dis-sim-01", 5U}, hr).ok());

    // Duplicate & invalid updates rejected without advancing BSM version.
    FV_ASSERT(mgr->apply_exit_update(
        UpdateEnvelope{"dis-sim-01", 3U},
        ExitDynamicState{domain::ids::ExitId(501U), PassageStatus::Blocked, sim_meta}).code ==
              core::ErrorCode::AlreadyExists);
    FV_ASSERT(mgr->bsm_version() == 5U);

    // 3. Query state via BuildingQueryEngine.
    const auto snap_res = svc.current_snapshot();
    FV_ASSERT(snap_res.ok());
    {
        BuildingQueryEngine query(svc.state().static_model.value(), snap_res.value());
        const auto hz = query.hazards_on_floor(domain::ids::FloorId(1U));
        FV_ASSERT(hz.ok() && hz.value().items.size() == 1U);
        FV_ASSERT(hz.value().items[0].meta.epistemic == EpistemicLabel::Simulated);

        const auto occ = query.occupants_in_zone(domain::ids::ZoneId(10U));
        FV_ASSERT(occ.ok() && occ.value().items.size() == 1U &&
                  occ.value().items[0].estimated_count == 3U);
    }

    // 4. Save checkpoint, restart BuildingStateService, restore checkpoint, and re-query.
    FV_ASSERT(svc.save_checkpoint(cp_path).ok());
    const std::uint64_t saved_hash = snap_res.value().integrity_hash;
    svc.stop();

    services::BuildingStateService restarted_svc;
    FV_ASSERT(restarted_svc.start(dev_cfg, std::make_unique<TestOnlyNoopIpcServer>()).ok());
    FV_ASSERT(restarted_svc.restore_checkpoint(cp_path).ok());
    FV_ASSERT(restarted_svc.state().version == 5U);

    const auto restored_snap = restarted_svc.current_snapshot();
    FV_ASSERT(restored_snap.ok());
    FV_ASSERT(restored_snap.value().bsm_version == 5U);
    FV_ASSERT(restored_snap.value().integrity_hash == saved_hash);
    FV_ASSERT(restored_snap.value().sensors.size() == 1U);

    {
        BuildingQueryEngine query(restarted_svc.state().static_model.value(), restored_snap.value());
        const auto occ = query.occupants_in_zone(domain::ids::ZoneId(10U));
        FV_ASSERT(occ.ok() && occ.value().items.size() == 1U);
        const auto adj = query.adjacent_spaces(
            SpaceRef{SpaceKind::Room, 101U}, domain::ids::FloorId(1U));
        FV_ASSERT(adj.ok() && adj.value().items.size() == 2U);
    }

    restarted_svc.stop();
    std::remove(cp_path.c_str());

    return 0;
}
