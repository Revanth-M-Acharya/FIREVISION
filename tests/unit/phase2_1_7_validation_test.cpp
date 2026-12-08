#include "test_harness.hpp"

#include "firevision/building_state/static_building_validator.hpp"

namespace {

firevision::building_state::StaticBuildingModel make_valid_static_building() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(101U);
    const domain::ids::FloorId f1(1U);
    const domain::ids::FloorId f2(2U);
    const geometry::Rectangle footprint{
        geometry::Point2D{0.0, 0.0},
        geometry::Size2D{units::Distance(40.0), units::Distance(25.0)}};

    StaticBuildingModel m;
    m.identity.id = b_id;
    m.identity.name = "Validation Tower";
    m.identity.classification = BuildingClassification::Commercial;
    m.identity.site = SiteMetadata{"site-01", "100 Way", "Test", "00000"};
    m.identity.reference_frame = ReferenceFrameMetadata{
        geometry::CoordinateFrame::Building,
        geometry::WorldCoordinate{geometry::Point3D{0.0, 0.0, 0.0}},
        units::Distance(0.0)};
    m.identity.declared_floor_count = 2U;
    m.identity.provenance = ValueProvenance{
        "map-01", ProvenanceKind::SyntheticDemo,
        time::Timestamp(1700000000000000000ULL, time::ClockDomain::System), 1U};

    m.floors.building_id = b_id;
    m.floors.floors.push_back(FloorModel{f1, b_id, 0, "G", FloorKind::Ground,
                                         units::Distance(0.0), units::Distance(3.5), footprint});
    m.floors.floors.push_back(FloorModel{f2, b_id, 1, "1", FloorKind::Standard,
                                         units::Distance(3.5), units::Distance(3.2), footprint});

    m.zones.building_id = b_id;
    m.zones.zones.push_back(ZoneModel{
        domain::ids::ZoneId(1U), b_id, f1, "Ground-Zone", ZoneClassification::FireCompartment,
        geometry::Polygon{{{0.0, 0.0}, {20.0, 0.0}, {20.0, 15.0}, {0.0, 15.0}}},
        {domain::ids::RoomId(10U)}, {}});

    m.rooms.building_id = b_id;
    const geometry::Polygon box{{{0.0, 0.0}, {10.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}}};
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(10U), f1, domain::ids::ZoneId(1U),
                                      "Lobby", RoomType::Lobby, box, units::Distance(3.5)});
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(20U), f2, domain::ids::ZoneId(0U),
                                      "Office", RoomType::Office, box, units::Distance(3.2)});

    m.infrastructure.building_id = b_id;
    m.infrastructure.staircases.push_back(StaircaseModel{
        domain::ids::StairId(301U), b_id, "Stair-A",
        geometry::Point2D{15.0, 5.0}, units::Distance(1.8), {f1, f2}, true});
    m.infrastructure.exits.push_back(ExitModel{
        domain::ids::ExitId(501U), f1, "MainExit",
        geometry::Point2D{5.0, 0.0}, units::Distance(2.0),
        SpaceRef{SpaceKind::Room, 10U}, true});

    return m;
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    StaticBuildingValidator validator;
    const validation::ValidationContext ctx{"BuildingStateEngine", "StaticBuildingModel"};

    // 1. Valid multi-floor static building passes with 0 errors and 0 warnings.
    const StaticBuildingModel valid = make_valid_static_building();
    const auto ok_report = validator.validate(valid, ctx);
    FV_ASSERT(ok_report.is_valid());
    FV_ASSERT(ok_report.error_count() == 0U);
    FV_ASSERT(ok_report.warning_count() == 0U);

    // 2. Minimal 1-floor, 1-room, 0-exit structure produces 0 errors and 1 advisory warning.
    {
        StaticBuildingModel minimal = valid;
        minimal.identity.declared_floor_count = 1U;
        minimal.floors.floors.pop_back();
        minimal.rooms.rooms.pop_back();
        minimal.infrastructure.staircases.clear();
        minimal.infrastructure.exits.clear();

        const auto rep = validator.validate(minimal, ctx);
        FV_ASSERT(rep.is_valid());
        FV_ASSERT(rep.error_count() == 0U);
        FV_ASSERT(rep.warning_count() == 1U);
        FV_ASSERT(rep.issues[0].code == "BSM-W-001");
    }

    // 3. Multiple simultaneous errors reported in one pass with deterministic ordering.
    {
        StaticBuildingModel broken = valid;
        broken.identity.declared_floor_count = 99U;                      // BSM-X-002
        broken.floors.floors[1].elevation = units::Distance(-1.0);       // BSM-X-003-1 (inverted elevation)
        broken.rooms.rooms[1].zone_id = domain::ids::ZoneId(1U);         // BSM-X-004-1 (Floor 1 zone on Floor 2 room)
        broken.rooms.rooms[0].boundary.vertices[1].x = 100.0;            // BSM-RM-* (outside floor footprint)

        const auto rep1 = validator.validate(broken, ctx);
        const auto rep2 = validator.validate(broken, ctx);
        FV_ASSERT(!rep1.is_valid());
        FV_ASSERT(rep1.error_count() >= 4U);
        FV_ASSERT(rep1.issues == rep2.issues);

        bool threw = false;
        try {
            rep1.throw_if_invalid();
        } catch (const validation::ValidationException&) {
            threw = true;
        }
        FV_ASSERT(threw);
    }

    // 4. Empty default model rejected cleanly with multiple errors.
    {
        const StaticBuildingModel empty{};
        const auto rep = validator.validate(empty, ctx);
        FV_ASSERT(!rep.is_valid());
        FV_ASSERT(rep.error_count() > 0U);
    }

    return 0;
}
