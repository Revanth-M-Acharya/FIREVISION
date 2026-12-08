#include "test_harness.hpp"

#include <limits>
#include <vector>

#include "firevision/building_state/floor_model.hpp"

namespace {

firevision::building_state::FloorCollection make_valid_floors() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(101U);
    const geometry::Rectangle rect{geometry::Point2D{0.0, 0.0},
                                   geometry::Size2D{units::Distance(40.0), units::Distance(25.0)}};

    FloorCollection col;
    col.building_id = b_id;
    // Deliberately insert out of order to test sort_deterministic().
    col.floors.push_back(FloorModel{domain::ids::FloorId(3U), b_id, 1, "M",
                                    FloorKind::Mezzanine, units::Distance(3.5),
                                    units::Distance(3.0), rect});
    col.floors.push_back(FloorModel{domain::ids::FloorId(1U), b_id, -1, "B1",
                                    FloorKind::Basement, units::Distance(-3.5),
                                    units::Distance(3.5), rect});
    col.floors.push_back(FloorModel{domain::ids::FloorId(2U), b_id, 0, "G",
                                    FloorKind::Ground, units::Distance(0.0),
                                    units::Distance(3.5), rect});
    return col;
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    FloorCollectionValidator validator;
    const validation::ValidationContext ctx{"BuildingStateEngine", "FloorCollection"};
    FloorCollectionSerializer serializer;

    // 1. Deterministic ordering & non-numeric labels ("B1", "G", "M").
    FloorCollection col = make_valid_floors();
    col.sort_deterministic();
    FV_ASSERT(col.floors[0].label == "B1" && col.floors[0].order_index == -1);
    FV_ASSERT(col.floors[1].label == "G" && col.floors[1].order_index == 0);
    FV_ASSERT(col.floors[2].label == "M" && col.floors[2].order_index == 1);
    FV_ASSERT(validator.validate(col, ctx).is_valid());
    FV_ASSERT(col.floors[1].local_origin().floor_index == 0);
    FV_ASSERT(col.floors[0].to_domain_floor().level_index == -1);

    // 2. Building membership mismatch rejected.
    {
        FloorCollection bad = col;
        bad.floors[0].building_id = domain::ids::BuildingId(999U);
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 3. Duplicate FloorId & duplicate order_index rejected.
    {
        FloorCollection bad = col;
        bad.floors[1].id = bad.floors[0].id;
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        FloorCollection bad = col;
        bad.floors[1].order_index = bad.floors[0].order_index;
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 4. Absent/invalid elevation or height rejected.
    {
        FloorCollection bad = col;
        bad.floors[0].elevation = units::Distance(std::numeric_limits<double>::quiet_NaN());
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }
    {
        FloorCollection bad = col;
        bad.floors[0].height = units::Distance(0.0);
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 5. Invalid footprint geometry rejected.
    {
        FloorCollection bad = col;
        bad.floors[0].footprint.size.width = units::Distance(-5.0);
        FV_ASSERT(!validator.validate(bad, ctx).is_valid());
    }

    // 6. Serialization round trip & malformed data rejection.
    const std::vector<std::uint8_t> bytes = serializer.serialize_bytes(col);
    FV_ASSERT(!bytes.empty());

    FloorCollection restored;
    FV_ASSERT(serializer.deserialize_bytes(bytes, restored));
    FV_ASSERT(restored == col);

    std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + 10);
    FV_ASSERT(!serializer.deserialize_bytes(truncated, restored));

    std::vector<std::uint8_t> bad_magic = bytes;
    bad_magic[0] ^= 0xFFU;
    FV_ASSERT(!serializer.deserialize_bytes(bad_magic, restored));

    return 0;
}
