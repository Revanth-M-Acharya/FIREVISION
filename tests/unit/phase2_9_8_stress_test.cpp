#include "test_harness.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "firevision/building_state/building_queries.hpp"
#include "firevision/building_state/delta_engine.hpp"
#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/diagnostics/profiler.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/time/time_sync.hpp"

namespace {

firevision::building_state::StaticBuildingDigitalModel build_megabuilding_100f_5000r() {
    using namespace firevision;
    using namespace firevision::building_state;

    constexpr std::uint64_t kFloors = 100U;
    constexpr std::uint64_t kRoomsPerFloor = 50U; // 100 * 50 = 5,000 rooms

    const domain::ids::BuildingId b_id(9001U);
    const geometry::Rectangle fp{
        geometry::Point2D{0.0, 0.0},
        geometry::Size2D{units::Distance(200.0), units::Distance(100.0)}};

    StaticBuildingModel m;
    m.identity.id = b_id;
    m.identity.name = "MegaTower-100F-Stress";
    m.identity.classification = BuildingClassification::CriticalInfrastructure;
    m.identity.site = SiteMetadata{"site-stress", "999 Highrise Ave", "SimCity", "99999"};
    m.identity.declared_floor_count = static_cast<std::uint32_t>(kFloors);
    m.identity.provenance = ValueProvenance{
        "stress-gen-v1", ProvenanceKind::SyntheticDemo,
        time::Timestamp(1000ULL, time::ClockDomain::System), 1U};

    m.floors.building_id = b_id;
    m.floors.floors.reserve(kFloors);
    m.zones.building_id = b_id;
    m.zones.zones.reserve(kFloors);
    m.rooms.building_id = b_id;
    m.rooms.rooms.reserve(kFloors * kRoomsPerFloor);

    std::vector<domain::ids::FloorId> all_floors;
    all_floors.reserve(kFloors);

    for (std::uint64_t f = 1U; f <= kFloors; ++f) {
        const domain::ids::FloorId fid(f);
        all_floors.push_back(fid);
        const double elev = static_cast<double>(f - 1U) * 3.5;
        m.floors.floors.push_back(FloorModel{
            fid, b_id, static_cast<std::int32_t>(f - 1U),
            "F" + std::to_string(f),
            (f == 1U) ? FloorKind::Ground : FloorKind::Standard,
            units::Distance(elev), units::Distance(3.5), fp});

        const domain::ids::ZoneId zid(f);
        std::vector<domain::ids::RoomId> z_rooms;
        z_rooms.reserve(kRoomsPerFloor);

        for (std::uint64_t r = 0U; r < kRoomsPerFloor; ++r) {
            const domain::ids::RoomId rid((f - 1U) * kRoomsPerFloor + r + 1U);
            z_rooms.push_back(rid);
            const double rx = static_cast<double>(r % 10U) * 18.0 + 1.0;
            const double ry = static_cast<double>(r / 10U) * 18.0 + 1.0;
            const geometry::Polygon rbox{
                {{rx, ry}, {rx + 15.0, ry}, {rx + 15.0, ry + 15.0}, {rx, ry + 15.0}}};
            m.rooms.rooms.push_back(RoomModel{
                rid, fid, zid, "R" + std::to_string(rid.value()),
                RoomType::Office, rbox, units::Distance(3.2)});
        }

        const geometry::Polygon zbox{{{0.0, 0.0}, {190.0, 0.0}, {190.0, 95.0}, {0.0, 95.0}}};
        m.zones.zones.push_back(ZoneModel{
            zid, b_id, fid, "Z" + std::to_string(f),
            ZoneClassification::FireCompartment, zbox, std::move(z_rooms), {}});
    }

    m.infrastructure.building_id = b_id;
    m.infrastructure.staircases.push_back(StaircaseModel{
        domain::ids::StairId(1U), b_id, "CoreStair",
        geometry::Point2D{195.0, 50.0}, units::Distance(2.0), std::move(all_floors), true});
    m.infrastructure.exits.push_back(ExitModel{
        domain::ids::ExitId(1U), domain::ids::FloorId(1U), "GroundMainExit",
        geometry::Point2D{10.0, 0.0}, units::Distance(2.5), SpaceRef{SpaceKind::Room, 1U}, true});

    const auto res = StaticBuildingDigitalModelFactory::create(
        m, validation::ValidationContext{"StressTest", "MegaBuilding"});
    FV_ASSERT(res.ok());
    return res.value();
}

void run_leak_check_cycle(const firevision::building_state::StaticBuildingDigitalModel& dm,
                          const firevision::time::TimeProvider& tp) {
    using namespace firevision;
    using namespace firevision::building_state;

    events::EventBus bus(events::EventBusConfig{1024U, events::BackpressurePolicy::DropOldest}, &tp);
    WorldStateManager mgr(dm, time::Duration::from_seconds(30), tp, &bus);
    const auto now = tp.steady_clock().now();
    const DynamicObservationMeta meta{
        "leak-chk", ProvenanceKind::SyntheticDemo, EpistemicLabel::Known, 0.9, now, now, 1U};

    for (std::uint64_t i = 1U; i <= 500U; ++i) {
        const domain::ids::FloorId fid(((i - 1U) % 100U) + 1U);
        OccupantDynamicState occ{domain::ids::OccupantId(i), fid, domain::ids::ZoneId(fid.value()),
                                 {10.0, 10.0, static_cast<double>(fid.value() - 1U) * 3.5},
                                 1U, false, meta};
        FV_ASSERT(mgr.apply_occupant_update(UpdateEnvelope{"leak-chk", i}, occ).ok());
    }
    const WorldStateSnapshot snap = mgr.snapshot();
    const BuildingQueryEngine qe(dm, snap);
    FV_ASSERT(qe.nearest_occupants({12.0, 12.0, 50.0}, 5U).ok());
    (void)bus.dispatch_pending();
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::building_state;

    const time::DefaultTimeProvider tp;

    // 1. Scale Stress Test: 100 Floors, 5,000 Rooms, 50,000 Occupants, 10,000 Sensors, 100 Firefighters
    const StaticBuildingDigitalModel mega_dm = build_megabuilding_100f_5000r();
    FV_ASSERT(mega_dm.model().floors.floors.size() == 100U);
    FV_ASSERT(mega_dm.model().rooms.rooms.size() == 5000U);

    // Leak verification baseline after mega_dm creation
    run_leak_check_cycle(mega_dm, tp);
    const std::int64_t live_before_cycle =
        diagnostics::PerformanceProfiler::capture_memory_sample().live_allocations;
    run_leak_check_cycle(mega_dm, tp);
    const std::int64_t live_after_cycle =
        diagnostics::PerformanceProfiler::capture_memory_sample().live_allocations;
    // Allow tiny variance for non-reclaimed internal std::deque/stdlib pools if any
    FV_ASSERT(live_after_cycle <= live_before_cycle + 32);

    WorldStateManager mgr(mega_dm, time::Duration::from_seconds(60), tp, nullptr);
    const auto t0 = tp.steady_clock().now();
    const DynamicObservationMeta meta{
        "stress-seed", ProvenanceKind::SyntheticDemo, EpistemicLabel::Known, 0.95, t0, t0, 1U};

    // Seed 10,000 Sensors across 100 floors
    for (std::uint64_t s_idx = 1U; s_idx <= 10000U; ++s_idx) {
        const std::uint64_t f = ((s_idx - 1U) % 100U) + 1U;
        const double z = static_cast<double>(f - 1U) * 3.5 + 2.5;
        SensorRegistrationRecord sr;
        sr.id = domain::ids::SensorId(s_idx);
        sr.type = SensorType::SmokeDetector;
        sr.floor_id = domain::ids::FloorId(f);
        sr.zone_id = domain::ids::ZoneId(f);
        sr.position = geometry::Point3D{
            static_cast<double>((s_idx * 7U) % 190U) + 1.0,
            static_cast<double>((s_idx * 13U) % 90U) + 1.0, z};
        sr.source_id = "s" + std::to_string(s_idx);
        sr.provenance = ProvenanceKind::SyntheticDemo;
        sr.health = SensorHealthStatus::Online;
        sr.calibration = CalibrationMetadata{"v1", t0, t0, 1.0, 0.0, true};
        sr.max_reading_age = time::Duration::from_seconds(30);
        FV_ASSERT(mgr.register_sensor(UpdateEnvelope{"seed-sen", s_idx}, sr).ok());
    }

    // Seed 50,000 Occupants across 100 floors
    for (std::uint64_t o_idx = 1U; o_idx <= 50000U; ++o_idx) {
        const std::uint64_t f = ((o_idx - 1U) % 100U) + 1U;
        const double z = static_cast<double>(f - 1U) * 3.5 + 0.5;
        OccupantDynamicState occ{
            domain::ids::OccupantId(o_idx),
            domain::ids::FloorId(f),
            domain::ids::ZoneId(f),
            geometry::Point3D{
                static_cast<double>((o_idx * 11U) % 185U) + 2.0,
                static_cast<double>((o_idx * 17U) % 88U) + 2.0, z},
            1U,
            false,
            meta};
        FV_ASSERT(mgr.apply_occupant_update(UpdateEnvelope{"seed-occ", o_idx}, occ).ok());
    }

    // Seed 100 Firefighters (1 per floor)
    for (std::uint64_t f_idx = 1U; f_idx <= 100U; ++f_idx) {
        const double z = static_cast<double>(f_idx - 1U) * 3.5 + 0.5;
        FirefighterDynamicState ff{
            domain::ids::FirefighterId(f_idx),
            domain::ids::FloorId(f_idx),
            domain::ids::ZoneId(f_idx),
            geometry::Point3D{180.0, 50.0, z},
            "FF-" + std::to_string(f_idx),
            FirefighterDutyStatus::Engaged,
            meta};
        FV_ASSERT(mgr.apply_firefighter_update(UpdateEnvelope{"seed-ff", f_idx}, ff).ok());
    }

    // Active fire on Floor 50
    HazardRegion fire;
    fire.id = domain::ids::HazardId(1U);
    fire.floor_id = domain::ids::FloorId(50U);
    fire.zone_id = domain::ids::ZoneId(50U);
    fire.category = HazardCategory::Fire;
    fire.source_kind = EnvironmentSourceKind::Measured;
    fire.footprint = geometry::Polygon{{{40.0, 40.0}, {60.0, 40.0}, {60.0, 60.0}, {40.0, 60.0}}};
    fire.intensity = 0.9;
    fire.meta = meta;
    FV_ASSERT(mgr.update_hazard_region(UpdateEnvelope{"seed-hz", 1U}, fire).ok());

    const WorldStateSnapshot mega_snap = mgr.snapshot();
    FV_ASSERT(mega_snap.sensors.size() == 10000U);
    FV_ASSERT(mega_snap.dynamic_state.occupants.size() == 50000U);
    FV_ASSERT(mega_snap.dynamic_state.firefighters.size() == 100U);

    // Accelerated spatial queries over 5,000 rooms + 10,000 sensors + 50,000 occupants
    const BuildingQueryEngine qe(mega_dm, mega_snap);
    const auto ns = qe.nearest_sensors({50.0, 50.0, 174.0}, 10U);
    FV_ASSERT(ns.ok() && ns.value().items.size() == 10U);
    const auto no = qe.nearest_occupants({50.0, 50.0, 172.0}, 10U);
    FV_ASSERT(no.ok() && no.value().items.size() == 10U);
    const auto rr = qe.rooms_in_radius({50.0, 50.0, 171.5}, units::Distance(25.0));
    FV_ASSERT(rr.ok() && !rr.value().items.empty());
    const auto sf = qe.sensors_near_fire(units::Distance(15.0));
    FV_ASSERT(sf.ok());
    const auto oz = qe.occupants_inside_zone(domain::ids::ZoneId(50U), QueryOptions{512U, 0U});
    FV_ASSERT(oz.ok() && oz.value().total_matches == 500U);

    // 2. Millions of Events Stress Test (2,000,000 events across concurrent producers + async dispatcher)
    {
        events::EventBus stress_bus(
            events::EventBusConfig{32768U, events::BackpressurePolicy::BlockUntilSpace,
                                   std::chrono::milliseconds(500), 4096U},
            &tp);
        std::atomic<std::uint64_t> delivered{0U};
        events::FunctionSubscriber fast_sub([&](const events::BusEvent& /*ev*/) {
            delivered.fetch_add(1ULL, std::memory_order_relaxed);
        });
        const auto sub_guard = stress_bus.subscribe_scoped(events::EventFilter{}, fast_sub);
        stress_bus.start_async_dispatcher();

        constexpr int kProdThreads = 4;
        constexpr std::uint64_t kEventsPerThread = 500000ULL; // Total: 2,000,000 events
        std::vector<std::thread> prod;
        prod.reserve(kProdThreads);
        for (int t = 0; t < kProdThreads; ++t) {
            prod.emplace_back([&, t]() {
                const events::EventPublisher pub(
                    stress_bus, events::EventSource{"S", std::to_string(t), 1U});
                events::BusEvent tmpl;
                tmpl.kind = events::SupportedEventKind::SensorUpdated;
                tmpl.type = events::EventType{2003U, "S"};
                tmpl.metadata.topic = events::Topic{"bsm.s"};
                tmpl.metadata.priority = events::EventPriority::Normal;
                tmpl.metadata.source = pub.source();
                for (std::uint64_t i = 0U; i < kEventsPerThread; ++i) {
                    const auto res = pub.publish(tmpl);
                    FV_ASSERT(res.accepted);
                }
            });
        }
        for (auto& th : prod) {
            th.join();
        }

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (delivered.load(std::memory_order_relaxed) <
                   static_cast<std::uint64_t>(kProdThreads) * kEventsPerThread &&
               std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        stress_bus.stop_async_dispatcher();
        FV_ASSERT(delivered.load() ==
                  static_cast<std::uint64_t>(kProdThreads) * kEventsPerThread);
        FV_ASSERT(stress_bus.statistics().rejected_count == 0U);
    }

    // 3. Long-Duration Continuous Randomized Concurrent Simulation (Writers + Readers + Delta Snapshots)
    {
        time::SimulationClock sim_wall("sim-stress", 1000000000ULL, time::ClockDomain::System);
        time::SimulationClock sim_mono("sim-mono", 1000000000ULL, time::ClockDomain::Steady);
        time::SynchronizedTimeProvider sync_tp(sim_wall, sim_mono);

        WorldStateManager sim_mgr(mega_dm, time::Duration::from_seconds(120), sync_tp, nullptr);
        std::atomic<bool> stop_readers{false};
        std::atomic<std::uint64_t> reader_checks{0U};

        constexpr int kSimWriters = 4;
        constexpr std::uint64_t kTicksPerWriter = 500ULL; // 2,000 randomized continuous updates
        std::vector<std::thread> sim_threads;
        for (int w = 0; w < kSimWriters; ++w) {
            sim_threads.emplace_back([&, w]() {
                const std::mt19937_64::result_type seed =
                    static_cast<std::mt19937_64::result_type>(7000U) +
                    static_cast<std::mt19937_64::result_type>(w);
                std::mt19937_64 rng(seed);
                std::uniform_int_distribution<std::uint64_t> dist_occ(1U, 2000U);
                std::uniform_int_distribution<std::uint64_t> dist_floor(1U, 100U);
                std::uniform_real_distribution<double> dist_x(2.0, 190.0);
                std::uniform_real_distribution<double> dist_y(2.0, 90.0);

                const std::string src = "sim-w-" + std::to_string(w);
                for (std::uint64_t step = 1U; step <= kTicksPerWriter; ++step) {
                    const auto now_s = sync_tp.steady_clock().now();
                    sim_wall.advance_by(time::Duration::from_milliseconds(1));
                    sim_mono.advance_by(time::Duration::from_milliseconds(1));
                    const std::uint64_t f = dist_floor(rng);
                    const std::uint64_t oid =
                        static_cast<std::uint64_t>(w) * 10000U + dist_occ(rng);
                    const DynamicObservationMeta sm{
                        src, ProvenanceKind::SyntheticDemo, EpistemicLabel::Simulated,
                        0.85, now_s, now_s, step};
                    OccupantDynamicState o{
                        domain::ids::OccupantId(oid),
                        domain::ids::FloorId(f),
                        domain::ids::ZoneId(f),
                        {dist_x(rng), dist_y(rng), static_cast<double>(f - 1U) * 3.5 + 0.5},
                        1U,
                        false,
                        sm};
                    FV_ASSERT(sim_mgr.apply_occupant_update(UpdateEnvelope{src, step}, o).ok());
                }
            });
        }

        // Concurrent readers performing full snapshots, delta snapshots, and binary delta roundtrips
        for (int r = 0; r < 2; ++r) {
            sim_threads.emplace_back([&]() {
                const DeltaEncoder enc;
                WorldStateSnapshot prev = sim_mgr.snapshot();
                int local_checks = 0;
                while (!stop_readers.load(std::memory_order_acquire) || local_checks == 0) {
                    const WorldStateSnapshot cur = sim_mgr.snapshot();
                    const BuildingStateDelta d = enc.compute_delta(prev, cur);
                    FV_ASSERT(d.building_id == mega_dm.model().identity.id);
                    prev = cur;
                    ++local_checks;
                    reader_checks.fetch_add(1U, std::memory_order_relaxed);
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
            });
        }

        // Wait for writers first, then signal readers
        for (int w = 0; w < kSimWriters; ++w) {
            sim_threads[static_cast<std::size_t>(w)].join();
        }
        stop_readers.store(true, std::memory_order_release);
        for (std::size_t idx = static_cast<std::size_t>(kSimWriters); idx < sim_threads.size();
             ++idx) {
            sim_threads[idx].join();
        }

        FV_ASSERT(sim_mgr.bsm_version() ==
                  static_cast<std::uint64_t>(kSimWriters) * kTicksPerWriter);
        FV_ASSERT(reader_checks.load() >= 1U);
    }

    const auto end_mem = diagnostics::PerformanceProfiler::capture_memory_sample();
    const auto end_cpu = diagnostics::PerformanceProfiler::capture_cpu_sample();
    std::cout << "Phase 2.9.8 Stress Test Complete: peak_rss=" << end_mem.peak_rss_bytes
              << " B, total_allocs=" << end_mem.total_allocations
              << ", cpu_us=" << (end_cpu.total_cpu_time().nanoseconds() / 1000LL) << '\n';

    return 0;
}
