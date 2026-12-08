#include "test_harness.hpp"

#include <limits>
#include <vector>

#include "firevision/building_state/infrastructure_model.hpp"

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
    col.rooms.push_back(RoomModel{domain::ids::RoomId(10U), domain::ids::FloorId(1U),
                                  domain::ids::ZoneId(0U), "Lobby", RoomType::Lobby,
                                  geometry::Polygon{{{0.0, 0.0}, {10.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}}},
                                  units::Distance(3.5)});
    return col;
}

firevision::building_state::InfrastructureCollection make_valid_infra() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(101U);
    const domain::ids::FloorId f1(1U);
    const domain::ids::FloorId f2(2U);

    InfrastructureCollection infra;
    infra.building_id = b_id;

    infra.corridors.push_back(CorridorModel{
        CorridorId(201U), f1, "Main Hall",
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
        domain::ids::ExitId(501U), f1, "North Exit",
        geometry::Point2D{10.0, 0.0}, units::Distance(2.0),
        SpaceRef{SpaceKind::Corridor, 201U}, true});

    infra.doors.push_back(DoorModel{
        DoorId(601U), f1, "Lobby-Hall Door",
        geometry::Point2D{10.0, 5.0}, units::Distance(1.1),
        SpaceRef{SpaceKind::Room, 10U}, SpaceRef{SpaceKind::Corridor, 201U}, true});

    infra.windows.push_back(WindowModel{
        WindowId(701U), f1, domain::ids::RoomId(10U),
        geometry::Point2D{0.0, 5.0}, units::Distance(1.5), units::Distance(1.0), true});

    return infra;
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const FloorCollection floors = make_floors();
    const RoomCollection rooms = make_rooms();
    InfrastructureValidator validator(&floors, &rooms);
    const validation::ValidationContext ctx{"BuildingStateEngine", "InfrastructureCollection"};
    InfrastructureSerializer serializer;

    // 1. Valid infrastructure passes all 6 entity families & references.
    const InfrastructureCollection valid = make_valid_infra();
    FV_ASSERT(validator.validate(valid, ctx).is_valid());

    // 2. Dangling RoomId in Door rejected.
    {
        InfrastructureCollection bad = valid;
        bad.doors[0].space_a = SpaceRef{SpaceKind::Room, 9999U};
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 3. Door self-loop (space_a == space_b) rejected.
    {
        InfrastructureCollection bad = valid;
        bad.doors[0].space_b = bad.doors[0].space_a;
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 4. Cross-floor connector (< 2 floors or duplicate floor or unknown floor) rejected.
    {
        InfrastructureCollection bad = valid;
        bad.staircases[0].connected_floors = {domain::ids::FloorId(1U)};
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        InfrastructureCollection bad = valid;
        bad.elevators[0].served_floors = {domain::ids::FloorId(1U), domain::ids::FloorId(1U)};
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        InfrastructureCollection bad = valid;
        bad.staircases[0].connected_floors = {domain::ids::FloorId(1U), domain::ids::FloorId(99U)};
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 5. Duplicate ID within entity family rejected.
    {
        InfrastructureCollection bad = valid;
        bad.exits.push_back(bad.exits[0]);
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 6. Geometry constraints (zero-length corridor, negative width, NaN position).
    {
        InfrastructureCollection bad = valid;
        bad.corridors[0].centerline.end = bad.corridors[0].centerline.start;
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        InfrastructureCollection bad = valid;
        bad.windows[0].width = units::Distance(0.0);
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        InfrastructureCollection bad = valid;
        bad.doors[0].position.x = std::numeric_limits<double>::quiet_NaN();
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 7. Serialization round-trip & malformed data rejection.
    const std::vector<std::uint8_t> bytes = serializer.serialize_bytes(valid);
    FV_ASSERT(!bytes.empty());

    InfrastructureCollection restored;
    FV_ASSERT(serializer.deserialize_bytes(bytes, restored));
    FV_ASSERT(restored == valid);

    std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + 16);
    FV_ASSERT(!serializer.deserialize_bytes(truncated, restored));

    std::vector<std::uint8_t> bad_magic = bytes;
    bad_magic[0] ^= 0xFFU;
    FV_ASSERT(!serializer.deserialize_bytes(bad_magic, restored));

    return 0;
}
