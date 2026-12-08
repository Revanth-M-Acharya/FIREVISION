#include "test_harness.hpp"

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

#include "firevision/building_state/world_state_manager.hpp"

namespace {

class ThreadSafeTestDispatcher final : public firevision::events::EventDispatcher {
public:
    bool publish(const firevision::events::Event& event) override {
        std::lock_guard<std::mutex> lock(mtx);
        events.push_back(event);
        return true;
    }
    std::uint64_t subscribe(firevision::events::EventType /*type*/,
                            firevision::events::EventListener& /*listener*/) override {
        return 0U;
    }
    void unsubscribe(std::uint64_t /*subscription_id*/) noexcept override {}
    std::size_t dispatch_pending() override { return 0U; }

    std::size_t count() const {
        std::lock_guard<std::mutex> lock(mtx);
        return events.size();
    }

    mutable std::mutex mtx;
    std::vector<firevision::events::Event> events;
};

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
    m.identity.name = "WorldState Test Tower";
    m.identity.classification = BuildingClassification::Commercial;
    m.identity.site = SiteMetadata{"site-01", "10 Main", "Lab", "00000"};
    m.identity.declared_floor_count = 1U;
    m.identity.provenance = ValueProvenance{
        "map-01", ProvenanceKind::VerifiedFacilityMap,
        time::Timestamp(1000ULL, time::ClockDomain::System), 2U};

    m.floors.building_id = b_id;
    m.floors.floors.push_back(FloorModel{f1, b_id, 0, "G", FloorKind::Ground,
                                         units::Distance(0.0), units::Distance(3.5), fp});

    const geometry::Polygon box{{{0.0, 0.0}, {10.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}}};
    m.zones.building_id = b_id;
    m.zones.zones.push_back(ZoneModel{
        domain::ids::ZoneId(1U), b_id, f1, "Zone-G", ZoneClassification::FireCompartment,
        box, {domain::ids::RoomId(10U)}, {}});
    m.rooms.building_id = b_id;
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(10U), f1, domain::ids::ZoneId(1U),
                                      "Lobby", RoomType::Lobby, box, units::Distance(3.5)});
    m.infrastructure.building_id = b_id;
    m.infrastructure.exits.push_back(ExitModel{
        domain::ids::ExitId(501U), f1, "MainExit", geometry::Point2D{0.0, 0.0},
        units::Distance(2.0), SpaceRef{SpaceKind::Room, 10U}, true});
    m.infrastructure.doors.push_back(DoorModel{
        DoorId(601U), f1, "Lobby-Exit", geometry::Point2D{1.0, 0.0},
        units::Distance(1.1), SpaceRef{SpaceKind::Room, 10U},
        SpaceRef{SpaceKind::Exit, 501U}, true});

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
    ThreadSafeTestDispatcher dispatcher;
    WorldStateManager mgr(make_static_dm(), time::Duration::from_seconds(30), tp, &dispatcher);

    const auto now = tp.steady_clock().now();
    const DynamicObservationMeta ok_meta{
        "adapter-1", ProvenanceKind::VerifiedFacilityMap, EpistemicLabel::Known,
        0.95, now, now, 100U};

    // 1. Atomic updates & monotonic BSM version.
    FV_ASSERT(mgr.bsm_version() == 0U);
    FV_ASSERT(mgr.apply_door_update(
        UpdateEnvelope{"adapter-1", 1U},
        DoorDynamicState{DoorId(601U), DoorDynamicStatus::Open, ok_meta}).ok());
    FV_ASSERT(mgr.apply_exit_update(
        UpdateEnvelope{"adapter-1", 2U},
        ExitDynamicState{domain::ids::ExitId(501U), PassageStatus::Passable, ok_meta}).ok());

    EnvironmentalZoneCondition zc;
    zc.zone_id = domain::ids::ZoneId(1U);
    zc.floor_id = domain::ids::FloorId(1U);
    zc.source_kind = EnvironmentSourceKind::Measured;
    zc.temperature = units::Temperature(310.0);
    zc.humidity = units::Humidity(40.0);
    zc.pressure = units::Pressure(101325.0);
    zc.meta = ok_meta;
    FV_ASSERT(mgr.update_zone_condition(UpdateEnvelope{"adapter-1", 3U}, zc).ok());
    FV_ASSERT(mgr.bsm_version() == 3U);
    FV_ASSERT(dispatcher.count() == 3U);

    // 2. Duplicate envelope & empty source_id & invalid static ref preserve exact prior version.
    FV_ASSERT(mgr.apply_door_update(
        UpdateEnvelope{"adapter-1", 1U},
        DoorDynamicState{DoorId(601U), DoorDynamicStatus::Closed, ok_meta}).code ==
              core::ErrorCode::AlreadyExists);
    FV_ASSERT(mgr.apply_door_update(
        UpdateEnvelope{"", 4U},
        DoorDynamicState{DoorId(601U), DoorDynamicStatus::Closed, ok_meta}).code ==
              core::ErrorCode::InvalidArgument);
    FV_ASSERT(mgr.apply_door_update(
        UpdateEnvelope{"adapter-1", 5U},
        DoorDynamicState{DoorId(9999U), DoorDynamicStatus::Closed, ok_meta}).code ==
              core::ErrorCode::NotFound);
    FV_ASSERT(mgr.bsm_version() == 3U);

    // 3. Diagnostics & domain projection.
    const auto snap = mgr.snapshot();
    FV_ASSERT(snap.bsm_version == 3U && snap.map_revision == 2U && snap.integrity_hash != 0U);
    const auto dom = snap.to_domain_building_state(mgr.static_digital_model());
    FV_ASSERT(dom.version == 3U);
    FV_ASSERT(dom.exits.size() == 1U && dom.exits[0].passable);

    const auto diag = mgr.diagnostic_record();
    FV_ASSERT(diag.health.status == diagnostics::ServiceStatus::Healthy);
    FV_ASSERT(diag.metrics.messages_processed == 3U);
    FV_ASSERT(diag.metrics.errors_recorded == 3U);

    mgr.set_degraded(true, "Sensor link degraded");
    FV_ASSERT(mgr.current_status() == diagnostics::ServiceStatus::Degraded);
    FV_ASSERT(mgr.snapshot().degraded);
    mgr.set_degraded(false, "");

    // 4. Concurrent readers & writer consistency test.
    std::atomic<bool> writer_done{false};
    std::thread writer([&]() {
        for (std::uint64_t seq = 10U; seq < 60U; ++seq) {
            const auto t = tp.steady_clock().now();
            const DynamicObservationMeta m{
                "concurrent-writer", ProvenanceKind::SyntheticDemo, EpistemicLabel::Known,
                0.9, t, t, seq};
            (void)mgr.apply_door_update(
                UpdateEnvelope{"concurrent-writer", seq},
                DoorDynamicState{DoorId(601U),
                                 (seq % 2U == 0U) ? DoorDynamicStatus::Open : DoorDynamicStatus::Closed,
                                 m});
        }
        writer_done.store(true);
    });

    std::uint64_t last_seen_ver = 0U;
    while (!writer_done.load()) {
        const auto s = mgr.snapshot();
        FV_ASSERT(s.bsm_version >= last_seen_ver);
        FV_ASSERT(s.integrity_hash != 0U);
        last_seen_ver = s.bsm_version;
    }
    writer.join();
    FV_ASSERT(mgr.bsm_version() >= 55U);

    return 0;
}
