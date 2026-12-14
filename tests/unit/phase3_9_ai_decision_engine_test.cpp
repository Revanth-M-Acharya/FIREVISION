#include <atomic>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

#include "firevision/building_state/bsm_ai_decision_bridge.hpp"
#include "firevision/building_state/building_importer.hpp"
#include "firevision/core/ownership.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time.hpp"
#include "test_harness.hpp"
#include "test_fixture_locator.hpp"

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::AiDecisionEngine>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::BsmAiDecisionBridge>);

int main() {
    using namespace firevision;
    using namespace firevision::sensors;
    using namespace firevision::building_state;

    time::SimulationClock wall_clk("p39-wall", 8000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p39-mono", 8000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    const auto b_id = domain::ids::BuildingId(77U);
    const auto f_id = domain::ids::FloorId(1U);
    const auto z_clean = domain::ids::ZoneId(10U);
    const auto z_hot = domain::ids::ZoneId(20U);

    // 1. Best Route vs Safe Route & Blocked Route Avoidance
    {
        AiDecisionEngine engine(AiDecisionEngineConfig{}, "decision-1", &sync_tp);

        // Diamond topology:
        //   101 (Start) --10m--> 102 (Moderate Smoke Corridor) --10m--> 901 (Exit South)
        //   101 (Start) --22m--> 103 (Clean North Corridor)     --22m--> 902 (Exit North)
        engine.add_node({101U, domain::ids::RoomId(101U), f_id, z_clean, {}, DecisionNodeKind::Room,
                         {0.0, 0.0, 0.0}, "Lobby", false, false, false,
                         IsolationActuatorKind::FireDoor, 0U});
        engine.add_node({102U, domain::ids::RoomId(102U), f_id, z_hot, {}, DecisionNodeKind::Corridor,
                         {10.0, 0.0, 0.0}, "SmokyCorridor", false, false, false,
                         IsolationActuatorKind::FireDoor, 0U});
        engine.add_node({103U, domain::ids::RoomId(103U), f_id, z_clean, {}, DecisionNodeKind::Corridor,
                         {0.0, 22.0, 0.0}, "CleanCorridor", false, false, false,
                         IsolationActuatorKind::HvacSmokeDamper, 0U});
        engine.add_node({901U, {}, f_id, z_hot, domain::ids::ExitId(901U),
                         DecisionNodeKind::ExitExterior, {20.0, 0.0, 0.0}, "SouthExit", true,
                         false, false, IsolationActuatorKind::FireDoor, 0U});
        engine.add_node({902U, {}, f_id, z_clean, domain::ids::ExitId(902U),
                         DecisionNodeKind::ExitExterior, {0.0, 44.0, 0.0}, "NorthExit", true,
                         false, false, IsolationActuatorKind::FireDoor, 0U});

        engine.add_edge({1U, 101U, 102U, 301U, DecisionEdgeKind::DoorPortal, 10.0, 1.5, true, false,
                         false, false, {}});
        engine.add_edge({2U, 102U, 901U, 302U, DecisionEdgeKind::ExitPortal, 10.0, 1.5, true, false,
                         false, false, {}});
        engine.add_edge({3U, 101U, 103U, 303U, DecisionEdgeKind::FireBarrierDoor, 22.0, 1.8, true,
                         false, true, false, {}});
        engine.add_edge({4U, 103U, 902U, 304U, DecisionEdgeKind::ExitPortal, 22.0, 1.8, true, false,
                         false, false, {}});

        BuildingHazardSnapshot haz;
        haz.building_id = b_id;
        haz.assessed_at = mono_clk.now();

        RoomHazardAssessment r101;
        r101.room_id = domain::ids::RoomId(101U);
        r101.floor_id = f_id;
        r101.zone_id = z_clean;
        r101.hazard_score = 0.08;
        r101.safety_score = 0.92;
        r101.severity = RoomHazardSeverity::Safe;

        RoomHazardAssessment r102;
        r102.room_id = domain::ids::RoomId(102U);
        r102.floor_id = f_id;
        r102.zone_id = z_hot;
        r102.smoke_score = 0.50;
        r102.hazard_score = 0.52;
        r102.safety_score = 0.48;
        r102.severity = RoomHazardSeverity::Warning;
        r102.tenable = true;

        RoomHazardAssessment r103;
        r103.room_id = domain::ids::RoomId(103U);
        r103.floor_id = f_id;
        r103.zone_id = z_clean;
        r103.hazard_score = 0.04;
        r103.safety_score = 0.96;
        r103.severity = RoomHazardSeverity::Safe;

        haz.room_assessments = {r101, r102, r103};
        FV_ASSERT(engine.on_hazard_updated(haz).ok());

        const auto best_r =
            engine.compute_route_from_room(domain::ids::RoomId(101U), RouteProfile::FastestDirect);
        const auto safe_r =
            engine.compute_route_from_room(domain::ids::RoomId(101U), RouteProfile::SafestMinHazard);
        FV_ASSERT(best_r.passable && safe_r.passable);
        // Best route favors shorter South Exit (20m), Safe route avoids smoky 102 -> North Exit (44m)
        FV_ASSERT(best_r.target_exit_id == domain::ids::ExitId(901U));
        FV_ASSERT(safe_r.target_exit_id == domain::ids::ExitId(902U));
        FV_ASSERT(safe_r.max_segment_hazard < best_r.max_segment_hazard);

        // Escalate 102 to StructuralCollapse -> must report blocked & reroute Best to NorthExit!
        haz.room_assessments[1].collapse_risk = 0.85;
        haz.room_assessments[1].hazard_score = 0.92;
        haz.room_assessments[1].severity = RoomHazardSeverity::Unsurvivable;
        haz.room_assessments[1].tenable = false;
        FV_ASSERT(engine.on_hazard_updated(haz).ok());

        const auto plan2 = engine.latest_plan();
        FV_ASSERT(plan2.has_value());
        FV_ASSERT(!plan2->blocked_routes.empty());
        bool collapse_found = false;
        for (const auto& br : plan2->blocked_routes) {
            if (br.block_cause == RouteBlockCause::StructuralCollapse && br.reopen_unlikely) {
                collapse_found = true;
            }
        }
        FV_ASSERT(collapse_found);
        const auto rerouted_best =
            engine.compute_route_from_room(domain::ids::RoomId(101U), RouteProfile::FastestDirect);
        FV_ASSERT(rerouted_best.passable && rerouted_best.target_exit_id == domain::ids::ExitId(902U));
    }

    // 2. Isolation Directives, Evacuation Priority & Dynamic Replanning + Firefighter SCBA/RIT
    {
        AiDecisionEngine engine(AiDecisionEngineConfig{}, "decision-2", &sync_tp);

        engine.add_node({201U, domain::ids::RoomId(201U), f_id, z_hot, {}, DecisionNodeKind::UtilityHub,
                         {0.0, 0.0, 0.0}, "ElectricalRoom", false, false, true,
                         IsolationActuatorKind::ElectricalBreaker, 801U});
        engine.add_node({202U, domain::ids::RoomId(202U), f_id, z_clean, {}, DecisionNodeKind::Room,
                         {12.0, 0.0, 0.0}, "Ward", false, false, false,
                         IsolationActuatorKind::FireDoor, 0U});
        engine.add_node({203U, domain::ids::RoomId(203U), f_id, z_clean, {}, DecisionNodeKind::Corridor,
                         {24.0, 0.0, 0.0}, "CleanCorridor", false, false, false,
                         IsolationActuatorKind::FireDoor, 0U});
        engine.add_node({910U, {}, f_id, z_clean, domain::ids::ExitId(910U),
                         DecisionNodeKind::ExitExterior, {36.0, 0.0, 0.0}, "ExitWest", true, false,
                         false, IsolationActuatorKind::FireDoor, 0U});
        engine.add_node({911U, {}, f_id, z_clean, domain::ids::ExitId(911U),
                         DecisionNodeKind::ExitExterior, {12.0, 15.0, 0.0}, "ExitAlt", true, false,
                         false, IsolationActuatorKind::FireDoor, 0U});

        engine.add_edge({11U, 201U, 202U, 401U, DecisionEdgeKind::FireBarrierDoor, 12.0, 1.2, true,
                         false, true, false, {}});
        engine.add_edge({12U, 202U, 203U, 402U, DecisionEdgeKind::DoorPortal, 12.0, 1.5, true,
                         false, false, false, {}});
        engine.add_edge({13U, 203U, 910U, 403U, DecisionEdgeKind::ExitPortal, 12.0, 1.5, true,
                         false, false, false, {}});
        engine.add_edge({14U, 202U, 911U, 404U, DecisionEdgeKind::ExitPortal, 25.0, 1.4, true,
                         false, false, false, {}});

        OccupancyIntelligenceSnapshot occ;
        occ.captured_at = mono_clk.now();
        TrackedEntityRecord tr;
        tr.track_id = 5001U;
        tr.role = TrackedPersonRole::Patient;
        tr.movement_state = MovementState::Trapped;
        tr.floor_id = f_id;
        tr.room_id = domain::ids::RoomId(202U);
        occ.tracks.push_back(tr);
        FV_ASSERT(engine.on_occupancy_updated(occ).ok());

        BuildingHazardSnapshot haz;
        haz.building_id = b_id;
        haz.assessed_at = mono_clk.now();

        RoomHazardAssessment h201;
        h201.room_id = domain::ids::RoomId(201U);
        h201.floor_id = f_id;
        h201.zone_id = z_hot;
        h201.heat_score = 0.78;
        h201.smoke_score = 0.80;
        h201.electrical_risk = 0.72;
        h201.hazard_score = 0.82;
        h201.severity = RoomHazardSeverity::Critical;
        h201.evacuation_score = 0.65;

        RoomHazardAssessment h202;
        h202.room_id = domain::ids::RoomId(202U);
        h202.floor_id = f_id;
        h202.zone_id = z_clean;
        h202.hazard_score = 0.12;
        h202.safety_score = 0.88;
        h202.evacuation_score = 0.75;

        haz.room_assessments = {h201, h202};
        haz.max_hazard_score = 0.82;
        FV_ASSERT(engine.on_hazard_updated(haz).ok());

        // Inject squad twin: E1 (nominal) and E2 (Mayday!) -> triggers RIT + Withdraw override
        SquadDigitalTwinSnapshot squad;
        squad.captured_at = mono_clk.now();

        FirefighterDigitalTwinState ff1;
        ff1.firefighter_id = domain::ids::FirefighterId(1U);
        ff1.callsign = "Rescue-1";
        ff1.floor_id = f_id;
        ff1.room_id = domain::ids::RoomId(203U);
        ff1.air_tank.estimated_minutes_remaining = 23.0;

        FirefighterDigitalTwinState ff2;
        ff2.firefighter_id = domain::ids::FirefighterId(2U);
        ff2.callsign = "Attack-2";
        ff2.floor_id = f_id;
        ff2.room_id = domain::ids::RoomId(201U);
        ff2.air_tank.estimated_minutes_remaining = 2.0;
        ff2.comms.mayday_active = true;
        ff2.needs_rescue_rit = true;

        squad.firefighters = {ff1, ff2};
        FV_ASSERT(engine.on_firefighter_twin_updated(squad).ok());

        // Now manually block primary exit corridor 202->203 (edge 12) -> must force dynamic replan!
        FV_ASSERT(engine.set_edge_blocked(12U, true, "Ceiling collapse debris"));
        const auto replanned = engine.compute_plan(b_id);
        FV_ASSERT(replanned.ok());
        const auto& p = replanned.value();
        FV_ASSERT(p.replan_triggered);
        FV_ASSERT(p.plan_revision >= 2U);
        FV_ASSERT(!p.replan_history.empty());
        FV_ASSERT(!p.isolation_directives.empty());

        bool has_fire_door = false;
        bool has_breaker = false;
        for (const auto& iso : p.isolation_directives) {
            if (iso.actuator_kind == IsolationActuatorKind::FireDoor) {
                has_fire_door = true;
            }
            if (iso.actuator_kind == IsolationActuatorKind::ElectricalBreaker) {
                has_breaker = true;
            }
        }
        FV_ASSERT(has_fire_door && has_breaker);

        const auto* m1 = p.find_mission_for(domain::ids::FirefighterId(1U));
        const auto* m2 = p.find_mission_for(domain::ids::FirefighterId(2U));
        FV_ASSERT(m1 != nullptr && m2 != nullptr);
        FV_ASSERT(m1->kind == MissionOrderKind::RapidInterventionMayday);
        FV_ASSERT(m2->kind == MissionOrderKind::TacticalWithdraw);
        FV_ASSERT(m2->status == MissionOrderStatus::AbortedSafetyOverride);

        const auto* ev202 = [&]() -> const EvacuationPlanItem* {
            for (const auto& ev : p.evacuation_plan) {
                if (ev.room_id == domain::ids::RoomId(202U)) {
                    return &ev;
                }
            }
            return nullptr;
        }();
        FV_ASSERT(ev202 != nullptr);
        FV_ASSERT(ev202->requires_assisted_rescue);
        FV_ASSERT(ev202->safe_route.passable);
        FV_ASSERT(ev202->safe_route.target_exit_id == domain::ids::ExitId(911U));
    }

    // 3. Full BuildingImporter -> WorldStateManager -> BsmAiDecisionBridge + FVAD Codec & 4-Thread Stress
    {
        const std::string fixture = tests::locate_fixture("synthetic_building_v1.json");
        FV_ASSERT(!fixture.empty());
        BuildingImporter importer;
        auto imp = importer.import_json_file(fixture);
        FV_ASSERT(imp.success && imp.digital_model.has_value());

        WorldStateManager world(
            *imp.digital_model, time::Duration::from_seconds(30), sync_tp, nullptr);
        AiDecisionEngine engine(AiDecisionEngineConfig{}, "decision-bsm", nullptr);
        BsmAiDecisionBridge bridge(world);
        FV_ASSERT(bridge.seed_topology(engine) > 0U);
        auto sink_guard = engine.register_sink_scoped(&bridge);
        FV_ASSERT(sink_guard.is_active());

        const auto& m = imp.digital_model->model();
        FV_ASSERT(!m.rooms.rooms.empty());
        const auto sample_room = m.rooms.rooms.front();

        std::atomic<int> err_count{0};
        constexpr int kThreads = 4;
        constexpr int kIters = 50; // 200 total updates
        std::vector<std::thread> workers;
        for (int t = 0; t < kThreads; ++t) {
            workers.emplace_back([&, t]() {
                for (int i = 0; i < kIters; ++i) {
                    BuildingHazardSnapshot hs;
                    hs.building_id = m.identity.id;
                    hs.assessed_at = time::Timestamp{
                        static_cast<std::uint64_t>(9000000000ULL) +
                            (static_cast<std::uint64_t>(t) * static_cast<std::uint64_t>(100U) +
                             static_cast<std::uint64_t>(i)) *
                                static_cast<std::uint64_t>(1000000U),
                        time::ClockDomain::Steady};
                    RoomHazardAssessment ra;
                    ra.building_id = m.identity.id;
                    ra.floor_id = sample_room.floor_id;
                    ra.zone_id = sample_room.zone_id;
                    ra.room_id = sample_room.id;
                    ra.smoke_score = (i % 2 == 0) ? 0.55 : 0.15;
                    ra.heat_score = 0.30;
                    ra.hazard_score = (i % 3 == 0) ? 0.72 : 0.28;
                    ra.tenable = ra.hazard_score < 0.65;
                    hs.room_assessments.push_back(ra);
                    hs.max_hazard_score = ra.hazard_score;

                    if (!engine.on_hazard_updated(hs).ok()) {
                        err_count.fetch_add(1);
                    }
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
        FV_ASSERT(err_count.load() == 0);
        FV_ASSERT(bridge.synced_count() >= 200U);

        const auto latest = bridge.latest_plan();
        FV_ASSERT(latest.has_value());
        const auto bytes = AiDecisionBinaryCodec::serialize_plan(*latest);
        const auto decoded = AiDecisionBinaryCodec::deserialize_plan(bytes);
        FV_ASSERT(decoded.ok());
        FV_ASSERT(decoded.value() == *latest);

        auto corrupted = bytes;
        corrupted[corrupted.size() / 2U] ^= 0x5AU;
        FV_ASSERT(!AiDecisionBinaryCodec::deserialize_plan(corrupted).ok());

        const auto json = AiDecisionBinaryCodec::to_json(*latest);
        FV_ASSERT(json.find("\"plan_revision\"") != std::string::npos);

        const auto met = engine.metrics();
        FV_ASSERT(met.plans_generated >= 200U);
        std::printf(
            "Phase 3.9 AI Decision Engine Test Passed: plans=%llu, routes=%llu, avg_latency_ns=%.1f\n",
            static_cast<unsigned long long>(met.plans_generated),
            static_cast<unsigned long long>(met.routes_computed),
            met.average_latency_ns());
    }

    return 0;
}
