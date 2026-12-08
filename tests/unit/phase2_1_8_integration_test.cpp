#include "test_harness.hpp"

#include <memory>
#include <string>
#include <vector>

#include "firevision/building_state/static_building_digital_model.hpp"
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

firevision::building_state::StaticBuildingModel make_synthetic_multi_floor_building() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(500U);
    const domain::ids::FloorId f_b1(1U);
    const domain::ids::FloorId f_g(2U);
    const domain::ids::FloorId f_1(3U);
    const geometry::Rectangle fp{
        geometry::Point2D{0.0, 0.0},
        geometry::Size2D{units::Distance(50.0), units::Distance(30.0)}};

    StaticBuildingModel m;
    m.identity.id = b_id;
    m.identity.name = "Synthetic Demo Facility";
    m.identity.classification = BuildingClassification::Institutional;
    m.identity.site = SiteMetadata{"site-demo-01", "1 Synthetic Plaza", "LabCity", "00000"};
    m.identity.reference_frame = ReferenceFrameMetadata{
        geometry::CoordinateFrame::Building,
        geometry::WorldCoordinate{geometry::Point3D{0.0, 0.0, 0.0}},
        units::Distance(0.0)};
    m.identity.declared_floor_count = 3U;
    m.identity.provenance = ValueProvenance{
        "synthetic-map-v1", ProvenanceKind::SyntheticDemo,
        time::Timestamp(1700000000000000000ULL, time::ClockDomain::System), 1U};

    m.floors.building_id = b_id;
    m.floors.floors.push_back(FloorModel{f_b1, b_id, -1, "B1", FloorKind::Basement,
                                         units::Distance(-3.5), units::Distance(3.5), fp});
    m.floors.floors.push_back(FloorModel{f_g, b_id, 0, "G", FloorKind::Ground,
                                         units::Distance(0.0), units::Distance(4.0), fp});
    m.floors.floors.push_back(FloorModel{f_1, b_id, 1, "1", FloorKind::Standard,
                                         units::Distance(4.0), units::Distance(3.5), fp});

    const geometry::Polygon rect_room{{{0.0, 0.0}, {12.0, 0.0}, {12.0, 10.0}, {0.0, 10.0}}};
    m.zones.building_id = b_id;
    m.zones.zones.push_back(ZoneModel{
        domain::ids::ZoneId(10U), b_id, f_g, "Ground-West-Compartment",
        ZoneClassification::FireCompartment,
        geometry::Polygon{{{0.0, 0.0}, {25.0, 0.0}, {25.0, 20.0}, {0.0, 20.0}}},
        {domain::ids::RoomId(102U)}, {CorridorId(201U)}});

    m.rooms.building_id = b_id;
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(101U), f_b1, domain::ids::ZoneId(0U),
                                      "PumpRoom", RoomType::Mechanical, rect_room,
                                      units::Distance(3.2)});
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(102U), f_g, domain::ids::ZoneId(10U),
                                      "MainLobby", RoomType::Lobby, rect_room,
                                      units::Distance(3.8)});
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(103U), f_1, domain::ids::ZoneId(0U),
                                      "Lab101", RoomType::Office, rect_room,
                                      units::Distance(3.2)});

    m.infrastructure.building_id = b_id;
    m.infrastructure.corridors.push_back(CorridorModel{
        CorridorId(201U), f_g, "GroundCorridor",
        geometry::LineSegment{{12.0, 5.0, 0.0}, {30.0, 5.0, 0.0}},
        units::Distance(2.5), {domain::ids::RoomId(102U)}});
    m.infrastructure.staircases.push_back(StaircaseModel{
        domain::ids::StairId(301U), b_id, "CoreStair",
        geometry::Point2D{32.0, 5.0}, units::Distance(1.8), {f_b1, f_g, f_1}, true});
    m.infrastructure.elevators.push_back(ElevatorModel{
        domain::ids::ElevatorId(401U), b_id, "FireElev",
        geometry::Point2D{36.0, 5.0},
        geometry::Size2D{units::Distance(2.0), units::Distance(2.2)},
        {f_b1, f_g, f_1}, true});
    m.infrastructure.exits.push_back(ExitModel{
        domain::ids::ExitId(501U), f_g, "SouthExit",
        geometry::Point2D{15.0, 0.0}, units::Distance(2.2),
        SpaceRef{SpaceKind::Corridor, 201U}, true});
    m.infrastructure.doors.push_back(DoorModel{
        DoorId(601U), f_g, "Corridor-Stair-G",
        geometry::Point2D{31.0, 5.0}, units::Distance(1.1),
        SpaceRef{SpaceKind::Corridor, 201U}, SpaceRef{SpaceKind::Staircase, 301U}, true});
    m.infrastructure.doors.push_back(DoorModel{
        DoorId(602U), f_b1, "Pump-Stair-B1",
        geometry::Point2D{12.0, 5.0}, units::Distance(1.0),
        SpaceRef{SpaceKind::Room, 101U}, SpaceRef{SpaceKind::Staircase, 301U}, true});
    m.infrastructure.doors.push_back(DoorModel{
        DoorId(603U), f_1, "Lab-Stair-1",
        geometry::Point2D{12.0, 5.0}, units::Distance(1.0),
        SpaceRef{SpaceKind::Room, 103U}, SpaceRef{SpaceKind::Staircase, 301U}, true});
    m.infrastructure.windows.push_back(WindowModel{
        WindowId(701U), f_1, domain::ids::RoomId(103U),
        geometry::Point2D{0.0, 5.0}, units::Distance(1.5), units::Distance(1.0), true});

    return m;
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const validation::ValidationContext ctx{"Phase2_1_8", "StaticBuildingDigitalModel"};

    // 1. End-to-end construction, validation, graph, and domain projection.
    const StaticBuildingModel raw = make_synthetic_multi_floor_building();
    const auto dm_res = StaticBuildingDigitalModelFactory::create(raw, ctx);
    FV_ASSERT(dm_res.ok());
    const StaticBuildingDigitalModel& dm = dm_res.value();
    FV_ASSERT(dm.validation_report().is_valid());
    FV_ASSERT(dm.graph().node_count() == 12U); // 3 rooms + 1 corridor + 3 stair + 3 elev + 1 exit + 1 ext

    const domain::BuildingState bs = dm.to_domain_building_state();
    FV_ASSERT(bs.building.id == domain::ids::BuildingId(500U));
    FV_ASSERT(bs.floors.size() == 3U);
    FV_ASSERT(bs.rooms.size() == 3U);
    FV_ASSERT(bs.zones.size() == 1U);
    FV_ASSERT(bs.exits.size() == 1U && !bs.exits[0].passable); // Static model never implies live passability

    // 2. Full binary serialization round-trip & malformed input rejection.
    const StaticBuildingDigitalModelSerializer serializer;
    const std::vector<std::uint8_t> bytes = serializer.serialize_bytes(dm);
    FV_ASSERT(!bytes.empty());

    StaticBuildingDigitalModel restored;
    FV_ASSERT(serializer.deserialize_bytes(bytes, restored));
    FV_ASSERT(restored.model().identity == dm.model().identity);
    FV_ASSERT(restored.model().floors == dm.model().floors);
    FV_ASSERT(restored.model().rooms == dm.model().rooms);
    FV_ASSERT(restored.model().infrastructure == dm.model().infrastructure);
    FV_ASSERT(restored.model().zones == dm.model().zones);
    FV_ASSERT(restored.graph().node_count() == dm.graph().node_count());

    std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + 20);
    FV_ASSERT(!serializer.deserialize_bytes(truncated, restored));

    // 3. BuildingStateService integration: starts empty, loads valid model, rejects invalid without corrupting state.
    services::BuildingStateService svc;
    const std::string dev_cfg = std::string(FIREVISION_SOURCE_DIR) + "/config/development.conf";
    FV_ASSERT(svc.start(dev_cfg, std::make_unique<TestOnlyNoopIpcServer>()).ok());
    FV_ASSERT(svc.state().initialized && !svc.state().has_static_model && svc.state().version == 0U);

    FV_ASSERT(svc.load_static_model(raw).ok());
    FV_ASSERT(svc.state().has_static_model && svc.state().version == 1U);

    StaticBuildingModel invalid = raw;
    invalid.identity.declared_floor_count = 99U;
    const auto fail_res = svc.load_static_model(invalid);
    FV_ASSERT(!fail_res.ok());
    FV_ASSERT(svc.state().version == 1U); // Prior valid state preserved
    FV_ASSERT(svc.state().has_static_model);

    svc.stop();
    FV_ASSERT(!svc.state().has_static_model);

    return 0;
}
