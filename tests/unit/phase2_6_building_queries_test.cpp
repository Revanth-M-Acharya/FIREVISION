#include "test_harness.hpp"

#include <vector>

#include "firevision/building_state/building_queries.hpp"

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
    m.identity.name = "Query Test Tower";
    m.identity.classification = BuildingClassification::Commercial;
    m.identity.site = SiteMetadata{"site-01", "10 Main", "Lab", "00000"};
    m.identity.declared_floor_count = 1U;
    m.identity.provenance = ValueProvenance{
        "map-01", ProvenanceKind::VerifiedFacilityMap,
        time::Timestamp(1000ULL, time::ClockDomain::System), 4U};

    m.floors.building_id = b_id;
    m.floors.floors.push_back(FloorModel{f1, b_id, 0, "G", FloorKind::Ground,
                                         units::Distance(0.0), units::Distance(3.5), fp});

    const geometry::Polygon box{{{0.0, 0.0}, {10.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}}};
    m.zones.building_id = b_id;
    m.zones.zones.push_back(ZoneModel{
        domain::ids::ZoneId(1U), b_id, f1, "Zone-G", ZoneClassification::FireCompartment,
        box, {domain::ids::RoomId(10U), domain::ids::RoomId(20U), domain::ids::RoomId(30U)}, {}});

    m.rooms.building_id = b_id;
    // Deliberately insert rooms in reverse ID order to test deterministic sorting.
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(30U), f1, domain::ids::ZoneId(1U),
                                      "Room-C", RoomType::Office, box, units::Distance(3.5)});
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(10U), f1, domain::ids::ZoneId(1U),
                                      "Room-A", RoomType::Lobby, box, units::Distance(3.5)});
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(20U), f1, domain::ids::ZoneId(1U),
                                      "Room-B", RoomType::Office, box, units::Distance(3.5)});

    m.infrastructure.building_id = b_id;
    m.infrastructure.exits.push_back(ExitModel{
        domain::ids::ExitId(501U), f1, "MainExit", geometry::Point2D{0.0, 0.0},
        units::Distance(2.0), SpaceRef{SpaceKind::Room, 10U}, true});
    m.infrastructure.doors.push_back(DoorModel{
        DoorId(601U), f1, "A-B", geometry::Point2D{5.0, 5.0},
        units::Distance(1.1), SpaceRef{SpaceKind::Room, 10U},
        SpaceRef{SpaceKind::Room, 20U}, true});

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

    // Populate sensors & dynamic state.
    for (std::uint64_t sid : {3U, 1U, 2U}) {
        SensorRegistrationRecord s;
        s.id = domain::ids::SensorId(sid);
        s.type = SensorType::TemperatureSensor;
        s.floor_id = domain::ids::FloorId(1U);
        s.zone_id = domain::ids::ZoneId(1U);
        s.position = geometry::Point3D{static_cast<double>(sid) * 2.0, 2.0, 2.0};
        s.source_id = "src-" + std::to_string(sid);
        s.provenance = ProvenanceKind::VerifiedFacilityMap;
        s.health = SensorHealthStatus::Online;
        s.calibration = CalibrationMetadata{"v1", now, now, 1.0, 0.0, true};
        s.max_reading_age = time::Duration::from_seconds(10);
        FV_ASSERT(mgr.register_sensor(UpdateEnvelope{"adapter-1", sid}, s).ok());
    }
    FV_ASSERT(mgr.apply_door_update(
        UpdateEnvelope{"adapter-1", 10U},
        DoorDynamicState{DoorId(601U), DoorDynamicStatus::Open, ok_meta}).ok());

    const auto snap = mgr.snapshot();
    BuildingQueryEngine q(mgr.static_digital_model(), snap);

    // 1. Lookup success & NotFound failure.
    const auto fl_ok = q.find_floor(domain::ids::FloorId(1U));
    FV_ASSERT(fl_ok.ok() && fl_ok.value().bsm_version == 4U && fl_ok.value().map_revision == 4U);
    FV_ASSERT(q.find_floor(domain::ids::FloorId(999U)).status().code == core::ErrorCode::NotFound);
    FV_ASSERT(q.find_door_state(DoorId(601U)).value().value.status == DoorDynamicStatus::Open);

    // 2. Stale snapshot version & invalid max_results bounds rejected.
    FV_ASSERT(q.find_floor(domain::ids::FloorId(1U), QueryOptions{10U, 999U}).status().code ==
              core::ErrorCode::Timeout);
    FV_ASSERT(q.rooms_on_floor(domain::ids::FloorId(1U), QueryOptions{0U, 0U}).status().code ==
              core::ErrorCode::InvalidArgument);
    FV_ASSERT(q.rooms_on_floor(domain::ids::FloorId(1U), QueryOptions{kMaxQueryResultLimit + 1U, 0U})
                  .status()
                  .code == core::ErrorCode::InvalidArgument);

    // 3. Deterministic ID ordering & bounded truncation flag.
    const auto all_rooms = q.rooms_on_floor(domain::ids::FloorId(1U));
    FV_ASSERT(all_rooms.ok() && !all_rooms.value().truncated && all_rooms.value().total_matches == 3U);
    FV_ASSERT(all_rooms.value().items[0].id == domain::ids::RoomId(10U));
    FV_ASSERT(all_rooms.value().items[1].id == domain::ids::RoomId(20U));
    FV_ASSERT(all_rooms.value().items[2].id == domain::ids::RoomId(30U));

    const auto limited_rooms = q.rooms_in_zone(domain::ids::ZoneId(1U), QueryOptions{2U, 0U});
    FV_ASSERT(limited_rooms.ok() && limited_rooms.value().truncated);
    FV_ASSERT(limited_rooms.value().total_matches == 3U);
    FV_ASSERT(limited_rooms.value().items.size() == 2U);

    // 4. Empty result set returns ok with 0 items.
    const auto empty_hazards = q.hazards_on_floor(domain::ids::FloorId(1U));
    FV_ASSERT(empty_hazards.ok() && empty_hazards.value().items.empty() &&
              !empty_hazards.value().truncated);

    // 5. Infrastructure topological adjacency (Room 10 connects to Room 20 via Door 601 and Exit 501).
    const auto adj = q.adjacent_spaces(SpaceRef{SpaceKind::Room, 10U}, domain::ids::FloorId(1U));
    FV_ASSERT(adj.ok() && adj.value().items.size() == 2U);

    // 6. Bounded spatial box query (includes sensor 1 at x=2 and sensor 2 at x=4, excludes sensor 3 at x=6).
    const geometry::BoundingBox box{{0.0, 0.0, 0.0}, {5.0, 5.0, 5.0}};
    const auto near_sensors = q.sensors_in_box(box);
    FV_ASSERT(near_sensors.ok() && near_sensors.value().items.size() == 2U);
    FV_ASSERT(near_sensors.value().items[0].id == domain::ids::SensorId(1U));
    FV_ASSERT(near_sensors.value().items[1].id == domain::ids::SensorId(2U));

    return 0;
}
