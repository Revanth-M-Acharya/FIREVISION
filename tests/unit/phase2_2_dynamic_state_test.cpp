#include "test_harness.hpp"

#include <vector>

#include "firevision/building_state/dynamic_building_state.hpp"

namespace {

class TestEventDispatcher final : public firevision::events::EventDispatcher {
public:
    bool publish(const firevision::events::Event& event) override {
        published.push_back(event);
        return true;
    }
    std::uint64_t subscribe(firevision::events::EventType /*type*/,
                            firevision::events::EventListener& /*listener*/) override {
        return 0U;
    }
    void unsubscribe(std::uint64_t /*subscription_id*/) noexcept override {}
    std::size_t dispatch_pending() override { return 0U; }

    std::vector<firevision::events::Event> published;
};

firevision::building_state::StaticBuildingDigitalModel make_static_dm() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(500U);
    const domain::ids::FloorId f1(1U);
    const domain::ids::FloorId f2(2U);
    const geometry::Rectangle fp{
        geometry::Point2D{0.0, 0.0},
        geometry::Size2D{units::Distance(40.0), units::Distance(25.0)}};

    StaticBuildingModel m;
    m.identity.id = b_id;
    m.identity.name = "Dynamic Test Tower";
    m.identity.classification = BuildingClassification::Commercial;
    m.identity.site = SiteMetadata{"site-01", "10 Main", "Lab", "00000"};
    m.identity.declared_floor_count = 2U;
    m.identity.provenance = ValueProvenance{
        "map-01", ProvenanceKind::SyntheticDemo,
        time::Timestamp(1000ULL, time::ClockDomain::System), 1U};

    m.floors.building_id = b_id;
    m.floors.floors.push_back(FloorModel{f1, b_id, 0, "G", FloorKind::Ground,
                                         units::Distance(0.0), units::Distance(3.5), fp});
    m.floors.floors.push_back(FloorModel{f2, b_id, 1, "1", FloorKind::Standard,
                                         units::Distance(3.5), units::Distance(3.5), fp});

    const geometry::Polygon box{{{0.0, 0.0}, {10.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}}};
    m.zones.building_id = b_id;
    m.zones.zones.push_back(ZoneModel{
        domain::ids::ZoneId(1U), b_id, f1, "Zone-G", ZoneClassification::FireCompartment,
        box, {domain::ids::RoomId(10U)}, {}});

    m.rooms.building_id = b_id;
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(10U), f1, domain::ids::ZoneId(1U),
                                      "Lobby", RoomType::Lobby, box, units::Distance(3.5)});
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(20U), f2, domain::ids::ZoneId(0U),
                                      "Office", RoomType::Office, box, units::Distance(3.5)});

    m.infrastructure.building_id = b_id;
    m.infrastructure.staircases.push_back(StaircaseModel{
        domain::ids::StairId(301U), b_id, "Stair-A",
        geometry::Point2D{15.0, 5.0}, units::Distance(1.8), {f1, f2}, true});
    m.infrastructure.elevators.push_back(ElevatorModel{
        domain::ids::ElevatorId(401U), b_id, "Elev-1",
        geometry::Point2D{20.0, 5.0},
        geometry::Size2D{units::Distance(2.0), units::Distance(2.0)}, {f1, f2}, true});
    m.infrastructure.exits.push_back(ExitModel{
        domain::ids::ExitId(501U), f1, "MainExit",
        geometry::Point2D{5.0, 0.0}, units::Distance(2.0),
        SpaceRef{SpaceKind::Room, 10U}, true});
    m.infrastructure.doors.push_back(DoorModel{
        DoorId(601U), f1, "Lobby-Stair",
        geometry::Point2D{12.0, 5.0}, units::Distance(1.1),
        SpaceRef{SpaceKind::Room, 10U}, SpaceRef{SpaceKind::Staircase, 301U}, true});

    const auto res = StaticBuildingDigitalModelFactory::create(
        m, validation::ValidationContext{"Test", "Static"});
    FV_ASSERT(res.ok());
    return res.value();
}

firevision::building_state::DynamicObservationMeta make_meta(
    const std::string& source,
    std::uint64_t ev_sec,
    std::uint64_t rx_sec,
    firevision::building_state::EpistemicLabel ep = firevision::building_state::EpistemicLabel::Known) {
    using namespace firevision;
    return building_state::DynamicObservationMeta{
        source,
        building_state::ProvenanceKind::SyntheticDemo,
        ep,
        0.95,
        time::Timestamp(ev_sec * 1000000000ULL, time::ClockDomain::Steady),
        time::Timestamp(rx_sec * 1000000000ULL, time::ClockDomain::Steady),
        1U};
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const StaticBuildingDigitalModel static_dm = make_static_dm();
    TestEventDispatcher dispatcher;
    DynamicBuildingStateTracker tracker(
        static_dm, time::Duration::from_seconds(10), &dispatcher);

    const time::Timestamp t_now(100ULL * 1000000000ULL, time::ClockDomain::Steady);

    // 1. Initial infrastructure state must be Unknown (never silently safe).
    const auto initial_snap = tracker.snapshot(t_now);
    FV_ASSERT(initial_snap.version == 0U);
    FV_ASSERT(initial_snap.doors.size() == 1U &&
              initial_snap.doors[0].status == DoorDynamicStatus::Unknown &&
              initial_snap.doors[0].meta.epistemic == EpistemicLabel::Unknown);

    // 2. Valid updates across all 7 dynamic entity types + event emission.
    FV_ASSERT(tracker.update_door(
        DoorDynamicState{DoorId(601U), DoorDynamicStatus::Open, make_meta("src-a", 95U, 96U)}).ok());
    FV_ASSERT(tracker.update_elevator(
        ElevatorDynamicState{domain::ids::ElevatorId(401U), ElevatorDynamicStatus::FireServiceRecall,
                             domain::ids::FloorId(1U), make_meta("src-a", 95U, 96U)}).ok());
    FV_ASSERT(tracker.update_stair(
        StairDynamicState{domain::ids::StairId(301U), PassageStatus::Passable,
                          make_meta("src-a", 95U, 96U)}).ok());
    FV_ASSERT(tracker.update_exit(
        ExitDynamicState{domain::ids::ExitId(501U), PassageStatus::Passable,
                         make_meta("src-a", 95U, 96U)}).ok());
    FV_ASSERT(tracker.update_occupant(
        OccupantDynamicState{domain::ids::OccupantId(1U), domain::ids::FloorId(1U),
                             domain::ids::ZoneId(1U), {2.0, 2.0, 0.0}, 2U, false,
                             make_meta("src-a", 95U, 96U)}).ok());
    FV_ASSERT(tracker.update_firefighter(
        FirefighterDynamicState{domain::ids::FirefighterId(1U), domain::ids::FloorId(1U),
                                domain::ids::ZoneId(1U), {1.0, 1.0, 0.0}, "E-1",
                                FirefighterDutyStatus::Engaged, make_meta("src-a", 95U, 96U)}).ok());
    FV_ASSERT(tracker.update_commander(
        CommanderDynamicState{domain::ids::CommanderId(1U), "IC-1", "IncidentCommander", true,
                              make_meta("src-a", 95U, 96U)}).ok());

    FV_ASSERT(tracker.current_version() == 7U);
    FV_ASSERT(dispatcher.published.size() == 7U);
    FV_ASSERT(tracker.recent_history().size() == 7U);

    // 3. Snapshot immutability + conflict detection from second disagreeing source.
    const auto snap_before_conflict = tracker.snapshot(t_now);
    FV_ASSERT(snap_before_conflict.doors[0].meta.epistemic == EpistemicLabel::Known);

    FV_ASSERT(tracker.update_door(
        DoorDynamicState{DoorId(601U), DoorDynamicStatus::Blocked, make_meta("src-b", 97U, 98U)}).ok());

    const auto snap_after_conflict = tracker.snapshot(t_now);
    FV_ASSERT(snap_before_conflict.doors[0].meta.epistemic == EpistemicLabel::Known);
    FV_ASSERT(snap_after_conflict.doors[0].meta.epistemic == EpistemicLabel::Conflicting);

    // 4. Out-of-order older event_time rejected.
    const auto ooo = tracker.update_door(
        DoorDynamicState{DoorId(601U), DoorDynamicStatus::Closed, make_meta("src-a", 90U, 99U)});
    FV_ASSERT(!ooo.ok());

    // 5. Invalid static references & confidence out-of-bounds rejected.
    FV_ASSERT(!tracker.update_door(
        DoorDynamicState{DoorId(9999U), DoorDynamicStatus::Open, make_meta("src-a", 99U, 99U)}).ok());
    auto bad_meta = make_meta("src-a", 99U, 99U);
    bad_meta.confidence = 1.5;
    FV_ASSERT(!tracker.update_exit(
        ExitDynamicState{domain::ids::ExitId(501U), PassageStatus::Blocked, bad_meta}).ok());

    // 6. Freshness expiry marks observations Stale.
    const time::Timestamp t_expired(120ULL * 1000000000ULL, time::ClockDomain::Steady);
    const auto stale_snap = tracker.snapshot(t_expired);
    FV_ASSERT(stale_snap.exits[0].meta.epistemic == EpistemicLabel::Stale);

    // 7. Validator & serialization round-trip + malformed data rejection.
    DynamicBuildingStateValidator val(&static_dm);
    FV_ASSERT(val.validate(snap_after_conflict,
                           validation::ValidationContext{"Test", "Dynamic"}).is_valid());

    DynamicBuildingStateSerializer ser;
    const std::vector<std::uint8_t> bytes = ser.serialize_bytes(snap_after_conflict);
    FV_ASSERT(!bytes.empty());

    DynamicBuildingStateSnapshot restored;
    FV_ASSERT(ser.deserialize_bytes(bytes, restored));
    FV_ASSERT(restored == snap_after_conflict);

    std::vector<std::uint8_t> truncated(bytes.begin(), bytes.begin() + 18);
    FV_ASSERT(!ser.deserialize_bytes(truncated, restored));

    return 0;
}
