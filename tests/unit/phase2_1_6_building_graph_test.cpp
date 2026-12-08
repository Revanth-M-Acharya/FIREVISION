#include "test_harness.hpp"

#include <algorithm>
#include <vector>

#include "firevision/building_state/building_graph.hpp"

namespace {

firevision::building_state::FloorCollection make_floors() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(101U);
    const geometry::Rectangle rect{geometry::Point2D{0.0, 0.0},
                                   geometry::Size2D{units::Distance(40.0), units::Distance(25.0)}};
    FloorCollection col;
    col.building_id = b_id;
    col.floors.push_back(FloorModel{domain::ids::FloorId(1U), b_id, 0, "G",
                                    FloorKind::Ground, units::Distance(0.0),
                                    units::Distance(3.5), rect});
    col.floors.push_back(FloorModel{domain::ids::FloorId(2U), b_id, 1, "1",
                                    FloorKind::Standard, units::Distance(3.5),
                                    units::Distance(3.2), rect});
    return col;
}

firevision::building_state::RoomCollection make_rooms() {
    using namespace firevision;
    using namespace firevision::building_state;

    RoomCollection col;
    col.building_id = domain::ids::BuildingId(101U);
    const geometry::Polygon box{{{0.0, 0.0}, {10.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}}};
    col.rooms.push_back(RoomModel{domain::ids::RoomId(10U), domain::ids::FloorId(1U),
                                  domain::ids::ZoneId(0U), "Lobby", RoomType::Lobby,
                                  box, units::Distance(3.5)});
    col.rooms.push_back(RoomModel{domain::ids::RoomId(20U), domain::ids::FloorId(2U),
                                  domain::ids::ZoneId(0U), "UpperOffice", RoomType::Office,
                                  box, units::Distance(3.2)});
    col.rooms.push_back(RoomModel{domain::ids::RoomId(30U), domain::ids::FloorId(1U),
                                  domain::ids::ZoneId(0U), "IsolatedVault", RoomType::Storage,
                                  box, units::Distance(3.5)});
    return col;
}

firevision::building_state::InfrastructureCollection make_infra() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(101U);
    const domain::ids::FloorId f1(1U);
    const domain::ids::FloorId f2(2U);

    InfrastructureCollection infra;
    infra.building_id = b_id;
    infra.corridors.push_back(CorridorModel{
        CorridorId(201U), f1, "Hall-G",
        geometry::LineSegment{{10.0, 5.0, 0.0}, {30.0, 5.0, 0.0}},
        units::Distance(2.5), {domain::ids::RoomId(10U)}});
    infra.staircases.push_back(StaircaseModel{
        domain::ids::StairId(301U), b_id, "Stair-A",
        geometry::Point2D{32.0, 5.0}, units::Distance(1.8), {f1, f2}, true});
    infra.elevators.push_back(ElevatorModel{
        domain::ids::ElevatorId(401U), b_id, "Elev-1",
        geometry::Point2D{35.0, 5.0},
        geometry::Size2D{units::Distance(2.0), units::Distance(2.2)},
        {f1, f2}, true});
    infra.exits.push_back(ExitModel{
        domain::ids::ExitId(501U), f1, "MainExit",
        geometry::Point2D{10.0, 0.0}, units::Distance(2.0),
        SpaceRef{SpaceKind::Corridor, 201U}, true});
    infra.doors.push_back(DoorModel{
        DoorId(601U), f1, "Hall-Stair-G",
        geometry::Point2D{31.0, 5.0}, units::Distance(1.1),
        SpaceRef{SpaceKind::Corridor, 201U}, SpaceRef{SpaceKind::Staircase, 301U}, true});
    infra.doors.push_back(DoorModel{
        DoorId(602U), f2, "Office-Stair-1",
        geometry::Point2D{31.0, 5.0}, units::Distance(1.1),
        SpaceRef{SpaceKind::Room, 20U}, SpaceRef{SpaceKind::Staircase, 301U}, true});
    return infra;
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const FloorCollection floors = make_floors();
    const RoomCollection rooms = make_rooms();
    const InfrastructureCollection infra = make_infra();

    // 1. Build static topology graph: 3 rooms + 1 corridor + 2 stair landings + 2 elev landings + 1 exit + 1 exterior = 10 nodes.
    const auto bg_res = BuildingGraphBuilder::build(floors, rooms, infra);
    FV_ASSERT(bg_res.ok());
    const BuildingGraph& bg = bg_res.value();
    FV_ASSERT(bg.node_count() == 10U);

    // Disconnected room ("IsolatedVault") exists with 0 outgoing edges.
    const auto vault_node =
        bg.find_node(SpaceRef{SpaceKind::Room, 30U}, domain::ids::FloorId(1U));
    FV_ASSERT(vault_node.ok());
    FV_ASSERT(bg.graph().edges_from(vault_node.value()).empty());

    // Vertical connector transitions across floors (Stair-A@G <-> Stair-A@1).
    const auto stair_g =
        bg.find_node(SpaceRef{SpaceKind::Staircase, 301U}, domain::ids::FloorId(1U));
    const auto stair_1 =
        bg.find_node(SpaceRef{SpaceKind::Staircase, 301U}, domain::ids::FloorId(2U));
    FV_ASSERT(stair_g.ok() && stair_1.ok());
    const auto& sg_edges = bg.graph().edges_from(stair_g.value());
    bool has_stair_up = false;
    for (const auto& e : sg_edges) {
        if (e.to == stair_1.value() && e.weight.kind == StaticEdgeKind::StairTransition &&
            e.weight.length.value() == 3.5) {
            has_stair_up = true;
        }
    }
    FV_ASSERT(has_stair_up);

    // One-way Exterior sink has 0 outgoing edges.
    const auto ext_node =
        bg.find_node(SpaceRef{SpaceKind::Exterior, 0U}, domain::ids::FloorId(0U));
    FV_ASSERT(ext_node.ok());
    FV_ASSERT(bg.graph().edges_from(ext_node.value()).empty());

    // 2. Deterministic construction regardless of input order.
    RoomCollection rev_rooms = rooms;
    std::reverse(rev_rooms.rooms.begin(), rev_rooms.rooms.end());
    InfrastructureCollection rev_infra = infra;
    std::reverse(rev_infra.doors.begin(), rev_infra.doors.end());

    const auto bg2_res = BuildingGraphBuilder::build(floors, rev_rooms, rev_infra);
    FV_ASSERT(bg2_res.ok());
    FV_ASSERT(bg2_res.value().node_count() == bg.node_count());
    FV_ASSERT(bg2_res.value().edge_count() == bg.edge_count());

    const BuildingGraphSerializer ser;
    FV_ASSERT(ser.serialize_building_graph(bg) == ser.serialize_building_graph(bg2_res.value()));

    // 3. Dangling reference in Door rejected.
    {
        InfrastructureCollection bad_infra = infra;
        bad_infra.doors[0].space_b = SpaceRef{SpaceKind::Room, 9999U};
        const auto bad_res = BuildingGraphBuilder::build(floors, rooms, bad_infra);
        FV_ASSERT(!bad_res.ok());
        FV_ASSERT(bad_res.status().code == core::ErrorCode::NotFound);
    }

    return 0;
}
