#include "test_harness.hpp"

#include <cmath>
#include <limits>
#include <vector>

#include "firevision/building_state/room_model.hpp"

namespace {

firevision::building_state::FloorCollection make_test_floors() {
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

firevision::building_state::RoomCollection make_valid_rooms() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(101U);
    RoomCollection rooms;
    rooms.building_id = b_id;

    // Rectangular room on floor 1, touching the boundary edge (0,0) -> (10,10).
    RoomModel lobby;
    lobby.id = domain::ids::RoomId(10U);
    lobby.floor_id = domain::ids::FloorId(1U);
    lobby.label = "Main Lobby";
    lobby.type = RoomType::Lobby;
    lobby.boundary = geometry::Polygon{{{0.0, 0.0}, {10.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}}};
    lobby.ceiling_height = units::Distance(3.5);
    rooms.rooms.push_back(lobby);

    // Non-rectangular L-shaped room on floor 2.
    RoomModel l_office;
    l_office.id = domain::ids::RoomId(20U);
    l_office.floor_id = domain::ids::FloorId(2U);
    l_office.label = "East Suite";
    l_office.type = RoomType::Office;
    l_office.boundary = geometry::Polygon{
        {{10.0, 5.0}, {25.0, 5.0}, {25.0, 15.0}, {18.0, 15.0}, {18.0, 10.0}, {10.0, 10.0}}};
    rooms.rooms.push_back(l_office);

    return rooms;
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const FloorCollection floors = make_test_floors();
    RoomCollectionValidator validator(&floors);
    const validation::ValidationContext ctx{"BuildingStateEngine", "RoomCollection"};
    RoomCollectionSerializer serializer;

    // 1. Valid rectangular & non-rectangular rooms pass containment and area checks.
    const RoomCollection valid = make_valid_rooms();
    FV_ASSERT(validator.validate(valid, ctx).is_valid());
    FV_ASSERT(std::abs(valid.rooms[0].compute_area().value() - 100.0) < 1e-6);
    // L-shape: (15x5) + (7x5) = 75 + 35 = 110 sq m.
    FV_ASSERT(std::abs(valid.rooms[1].compute_area().value() - 110.0) < 1e-6);
    FV_ASSERT(valid.rooms_on_floor(domain::ids::FloorId(1U)).size() == 1U);
    FV_ASSERT(valid.rooms[0].to_domain_room().area_sq_m > 99.9);
    FV_ASSERT(valid.rooms[0].local_origin().room_id == 10U);

    // 2. Invalid boundaries (< 3 vertices, collinear zero area, NaN, out-of-floor bounds).
    {
        RoomCollection bad = valid;
        bad.rooms[0].boundary.vertices.pop_back();
        bad.rooms[0].boundary.vertices.pop_back(); // 2 vertices
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        RoomCollection bad = valid;
        bad.rooms[0].boundary = geometry::Polygon{{{0.0, 0.0}, {5.0, 0.0}, {10.0, 0.0}}};
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        RoomCollection bad = valid;
        bad.rooms[0].boundary.vertices[0].x = std::numeric_limits<double>::quiet_NaN();
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        RoomCollection bad = valid;
        bad.rooms[0].boundary.vertices[1].x = 45.0; // Outside floor width 40.0
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 3. Unknown FloorId and duplicate RoomId rejected.
    {
        RoomCollection bad = valid;
        bad.rooms[0].floor_id = domain::ids::FloorId(999U);
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        RoomCollection bad = valid;
        bad.rooms[1].id = bad.rooms[0].id;
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 4. Serialization round trip & malformed input rejection.
    const std::vector<std::uint8_t> bytes = serializer.serialize_bytes(valid);
    FV_ASSERT(!bytes.empty());

    RoomCollection restored;
    FV_ASSERT(serializer.deserialize_bytes(bytes, restored));
    FV_ASSERT(restored == valid);

    std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + 14);
    FV_ASSERT(!serializer.deserialize_bytes(truncated, restored));

    std::vector<std::uint8_t> bad_magic = bytes;
    bad_magic[0] ^= 0xFFU;
    FV_ASSERT(!serializer.deserialize_bytes(bad_magic, restored));

    return 0;
}
