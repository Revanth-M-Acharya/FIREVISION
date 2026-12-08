#include "test_harness.hpp"

#include <limits>
#include <vector>

#include "firevision/building_state/zone_model.hpp"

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
    col.rooms.push_back(RoomModel{domain::ids::RoomId(20U), domain::ids::FloorId(2U),
                                  domain::ids::ZoneId(0U), "Upper Room", RoomType::Office,
                                  geometry::Polygon{{{0.0, 0.0}, {8.0, 0.0}, {8.0, 8.0}, {0.0, 8.0}}},
                                  units::Distance(3.2)});
    return col;
}

firevision::building_state::InfrastructureCollection make_infra() {
    using namespace firevision;
    using namespace firevision::building_state;

    InfrastructureCollection infra;
    infra.building_id = domain::ids::BuildingId(101U);
    infra.corridors.push_back(CorridorModel{
        CorridorId(201U), domain::ids::FloorId(1U), "Hall-1",
        geometry::LineSegment{{10.0, 5.0, 0.0}, {30.0, 5.0, 0.0}},
        units::Distance(2.5), {domain::ids::RoomId(10U)}});
    return infra;
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const FloorCollection floors = make_floors();
    const RoomCollection rooms = make_rooms();
    const InfrastructureCollection infra = make_infra();

    ZoneCollectionValidator validator(&floors, &rooms, &infra);
    const validation::ValidationContext ctx{"BuildingStateEngine", "ZoneCollection"};
    ZoneCollectionSerializer serializer;

    const domain::ids::BuildingId b_id(101U);
    const domain::ids::FloorId f1(1U);

    // 1. Valid overlapping zones + geometry-only empty-member zone.
    ZoneCollection valid;
    valid.building_id = b_id;
    valid.zones.push_back(ZoneModel{
        domain::ids::ZoneId(1U), b_id, f1, "North Compartment",
        ZoneClassification::FireCompartment,
        geometry::Polygon{{{0.0, 0.0}, {20.0, 0.0}, {20.0, 15.0}, {0.0, 15.0}}},
        {domain::ids::RoomId(10U)}, {CorridorId(201U)}});
    valid.zones.push_back(ZoneModel{
        domain::ids::ZoneId(2U), b_id, f1, "Staging Sector (Overlapping)",
        ZoneClassification::StagingArea,
        geometry::Polygon{{{5.0, 0.0}, {15.0, 0.0}, {15.0, 10.0}, {5.0, 10.0}}},
        {}, {}});
    FV_ASSERT(validator.validate(valid, ctx).is_valid());
    FV_ASSERT(valid.zones[0].to_domain_zone().id == domain::ids::ZoneId(1U));

    // 2. Empty zone (neither geometry nor members) rejected.
    {
        ZoneCollection bad = valid;
        bad.zones[1].boundary.vertices.clear();
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 3. Cross-floor / dangling RoomId membership rejected.
    {
        ZoneCollection bad = valid;
        bad.zones[0].member_rooms.push_back(domain::ids::RoomId(20U)); // Floor 2 room in Floor 1 zone
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        ZoneCollection bad = valid;
        bad.zones[0].member_corridors.push_back(CorridorId(999U));
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 4. Duplicate ZoneId, wrong BuildingId, unknown FloorId, out-of-bounds polygon rejected.
    {
        ZoneCollection bad = valid;
        bad.zones[1].id = bad.zones[0].id;
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        ZoneCollection bad = valid;
        bad.zones[0].building_id = domain::ids::BuildingId(777U);
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        ZoneCollection bad = valid;
        bad.zones[0].floor_id = domain::ids::FloorId(99U);
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        ZoneCollection bad = valid;
        bad.zones[0].boundary.vertices[1].x = 50.0; // Exceeds floor width 40.0
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 5. Serialization round-trip & malformed data rejection.
    const std::vector<std::uint8_t> bytes = serializer.serialize_bytes(valid);
    FV_ASSERT(!bytes.empty());

    ZoneCollection restored;
    FV_ASSERT(serializer.deserialize_bytes(bytes, restored));
    FV_ASSERT(restored == valid);

    std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + 12);
    FV_ASSERT(!serializer.deserialize_bytes(truncated, restored));

    std::vector<std::uint8_t> bad_magic = bytes;
    bad_magic[0] ^= 0xFFU;
    FV_ASSERT(!serializer.deserialize_bytes(bad_magic, restored));

    return 0;
}
