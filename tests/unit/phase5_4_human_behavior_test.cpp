#include "firevision/core/ownership.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/simulation/simulation.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <memory>
#include <set>
#include <thread>
#include <vector>

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::simulation::HumanBehaviorSimulator>);

namespace {

using namespace firevision;
using namespace firevision::simulation;

SimulatedFacilityTopology make_linear_topology() {
    SimulatedFacilityTopology topo{};
    topo.environment_tag = kSimulatedEnvironmentTag;

    SimRoomNode r101{101U, 1U, {4.0, 4.0, 0.0}, false, false, 4U, 6U, 1.0};
    SimRoomNode r102{102U, 1U, {12.0, 4.0, 0.0}, false, true, 4U, 3U, 1.5};
    SimRoomNode r900{900U, 1U, {20.0, 4.0, 0.0}, true, false, 4U, 6U, 4.0};
    SimRoomNode r103{103U, 2U, {12.0, 4.0, 3.2}, false, true, 4U, 3U, 1.5};
    topo.rooms[101U] = r101;
    topo.rooms[102U] = r102;
    topo.rooms[900U] = r900;
    topo.rooms[103U] = r103;

    topo.edges.push_back(SimPortalEdge{101U, 102U, 501U, 6.0, true});
    topo.edges.push_back(SimPortalEdge{102U, 101U, 501U, 6.0, true});
    topo.edges.push_back(SimPortalEdge{102U, 900U, 502U, 6.0, true});
    topo.edges.push_back(SimPortalEdge{900U, 102U, 502U, 6.0, true});
    topo.edges.push_back(SimPortalEdge{103U, 102U, 503U, 6.0, true});
    topo.edges.push_back(SimPortalEdge{102U, 103U, 503U, 6.0, true});
    return topo;
}

SimulatedAgentState make_agent(std::uint64_t id,
                               sensors::TrackedPersonRole role,
                               std::uint64_t room_id,
                               double panic = 0.0) {
    SimulatedAgentState ag{};
    ag.agent_id = id;
    ag.role = role;
    ag.floor_id = room_id == 103U ? 2U : 1U;
    ag.room_id = room_id;
    ag.panic_level = panic;
    ag.speed_mps = sensors::baseline_evacuation_speed_m_per_s(role);
    ag.environment_tag = kSimulatedEnvironmentTag;
    return ag;
}

void test_all_16_behaviors_and_8_roles() {
    assert(kHumanBehaviorKindCount == 16U);
    std::set<HumanBehaviorKind> seen;

    // 1. Walking, Running, FollowingCrowd, CrowdFormation, DoorCongestion, StairCongestion
    {
        HumanBehaviorSimulator sim("p54-crowd", 0ULL, 11ULL);
        sim.set_topology(make_linear_topology());

        // Single walker on room 103
        assert(sim.add_agent(make_agent(1U, sensors::TrackedPersonRole::People, 103U, 0.0)).ok());
        sim.step(0.1, HumanHazardInputs{});
        seen.insert(sim.find_agent(1U)->behavior); // Walking

        // Crowd + StairCongestion in stairwell 102 (stair_congestion_threshold == 3)
        assert(sim.add_agent(make_agent(2U, sensors::TrackedPersonRole::Visitor, 102U, 0.0)).ok());
        assert(sim.add_agent(make_agent(3U, sensors::TrackedPersonRole::Child, 102U, 0.0)).ok());
        assert(sim.add_agent(make_agent(4U, sensors::TrackedPersonRole::People, 102U, 0.0)).ok());
        sim.step(0.1, HumanHazardInputs{});
        seen.insert(sim.find_agent(2U)->behavior); // StairCongestion

        // Non-stair CrowdFormation + FollowingCrowd + DoorCongestion in room 101
        assert(sim.add_agent(make_agent(5U, sensors::TrackedPersonRole::People, 101U, 0.8)).ok());
        assert(sim.add_agent(make_agent(6U, sensors::TrackedPersonRole::Visitor, 101U, 0.0)).ok());
        assert(sim.add_agent(make_agent(7U, sensors::TrackedPersonRole::People, 101U, 0.0)).ok());
        sim.step(0.1, HumanHazardInputs{});
        seen.insert(sim.find_agent(5U)->behavior); // Running
        seen.insert(sim.find_agent(6U)->behavior); // FollowingCrowd
        seen.insert(sim.find_agent(7U)->behavior); // CrowdFormation

        // Add 4th occupant in 101 -> DoorCongestion (>= 4)
        assert(sim.add_agent(make_agent(8U, sensors::TrackedPersonRole::Maintenance, 101U, 0.0)).ok());
        sim.step(0.1, HumanHazardInputs{});
        seen.insert(sim.find_agent(7U)->behavior); // DoorCongestion
    }

    // 2. AvoidingFire, AvoidingSmoke, Confusion, Panic, Searching, Waiting
    {
        HumanBehaviorSimulator sim("p54-haz", 0ULL, 42ULL);
        sim.set_topology(make_linear_topology());

        assert(sim.add_agent(make_agent(10U, sensors::TrackedPersonRole::People, 101U, 0.0)).ok());
        assert(sim.add_agent(make_agent(11U, sensors::TrackedPersonRole::Visitor, 102U, 0.0)).ok());
        assert(sim.add_agent(make_agent(12U, sensors::TrackedPersonRole::Child, 102U, 0.0)).ok());

        HumanHazardInputs haz{};
        haz.room_hazards[101U] = RoomHazardObservation{101U, true, 0.2, 180.0, 50.0};
        haz.room_hazards[102U] = RoomHazardObservation{102U, false, 0.35, 35.0, 20.0};

        for (int i = 0; i < 6; ++i) {
            sim.step(0.1, haz);
            seen.insert(sim.find_agent(10U)->behavior); // AvoidingFire
            seen.insert(sim.find_agent(11U)->behavior); // AvoidingSmoke or Confusion
            seen.insert(sim.find_agent(12U)->behavior);
        }

        // Closed doors trap agent -> Panic / Searching / Waiting
        haz.door_open_overrides[501U] = false;
        haz.door_open_overrides[502U] = false;
        haz.door_open_overrides[503U] = false;
        sim.step(0.1, haz);
        seen.insert(sim.find_agent(10U)->behavior); // Panic (trapped + fire)
        seen.insert(sim.find_agent(11U)->behavior); // Waiting (trapped + no fire)

        // Firefighter staging -> Waiting; unblocked edge with all exits cut -> Searching
        SimulatedAgentState ff = make_agent(20U, sensors::TrackedPersonRole::Firefighter, 103U, 0.0);
        ff.responder_mode = SimulatedResponderBehavior::Staging;
        assert(sim.add_agent(ff).ok());
        sim.step(0.1, HumanHazardInputs{});
        seen.insert(sim.find_agent(20U)->behavior); // Waiting
    }

    // 3. Helping, VictimAssistance, FirefighterSearchPattern, RescueBehaviour + Searching
    {
        HumanBehaviorSimulator sim("p54-rescue", 0ULL, 77ULL);
        sim.set_topology(make_linear_topology());

        // Security helping Disabled in 101 -> Helping & VictimAssistance
        assert(sim.add_agent(make_agent(30U, sensors::TrackedPersonRole::Security, 101U)).ok());
        assert(sim.add_agent(make_agent(31U, sensors::TrackedPersonRole::Disabled, 101U)).ok());
        assert(sim.add_agent(make_agent(32U, sensors::TrackedPersonRole::Patient, 103U)).ok());

        // Cut exit 502 so people on 102 without exit path exhibit Searching toward open neighbors
        HumanHazardInputs haz_block{};
        haz_block.door_open_overrides[502U] = false;

        sim.step(0.1, haz_block);
        seen.insert(sim.find_agent(30U)->behavior); // Helping
        seen.insert(sim.find_agent(31U)->behavior); // VictimAssistance
        seen.insert(sim.find_agent(32U)->behavior); // Searching (exit 502 closed)

        // Firefighter enters 102 in SearchPattern -> extracts collapsed victim 40 from 103
        SimulatedAgentState victim = make_agent(40U, sensors::TrackedPersonRole::People, 103U);
        victim.collapsed = true;
        assert(sim.add_agent(victim).ok());

        SimulatedAgentState ff = make_agent(41U, sensors::TrackedPersonRole::Firefighter, 103U);
        ff.responder_mode = SimulatedResponderBehavior::Searching;
        assert(sim.add_agent(ff).ok());

        sim.step(0.1, HumanHazardInputs{});
        seen.insert(sim.find_agent(41U)->behavior); // RescueBehaviour
        seen.insert(sim.find_agent(40U)->behavior); // VictimAssistance

        // Step firefighter 42 in Searching when no victims in current room -> FirefighterSearchPattern
        SimulatedAgentState ff2 = make_agent(42U, sensors::TrackedPersonRole::Firefighter, 102U);
        ff2.responder_mode = SimulatedResponderBehavior::Searching;
        assert(sim.add_agent(ff2).ok());
        sim.step(0.1, HumanHazardInputs{});
        seen.insert(sim.find_agent(42U)->behavior); // FirefighterSearchPattern

        // Advance until ff 41 rescues victim 40 all the way out exit 900
        for (int i = 0; i < 30; ++i) {
            sim.step(1.0, HumanHazardInputs{});
        }
        assert(sim.find_agent(40U)->evacuated);
        assert(!sim.find_agent(40U)->collapsed);
        assert(sim.metrics().rescues_completed >= 1U);
    }

    assert(seen.size() == kHumanBehaviorKindCount);
}

void test_full_scenario_event_sensor_closed_loop_and_tsan() {
    const ScenarioDefinition def =
        ScenarioCatalog::create_preset(ScenarioPresetKind::OfficeFire, 42ULL);
    ScenarioEngine sc_eng("p54-sc");
    assert(sc_eng.register_scenario(def).ok());
    assert(sc_eng.activate_scenario(def.scenario_id).ok());
    const auto fac = sc_eng.build_facility_snapshot().value();

    events::EventBus bus(events::EventBusConfig{2048U, events::BackpressurePolicy::DropOldest});
    HumanBehaviorSimulator humans("p54-humans", def.start_time_ns, 42ULL);
    humans.attach_event_bus(&bus);
    assert(humans.init_from_facility(fac).ok());

    const auto m0 = humans.metrics();
    assert(m0.total_agents > 10U);
    assert(m0.evacuated_count == 0U);

    // Phase 5.2 event injection -> Phase 5.4 human hazards + Phase 5.3 virtual sensors
    EventInjectionEngine inj("p54-inj", def.start_time_ns, 42ULL);
    assert(inj.import_scenario_timeline(def).ok());

    VirtualSensorSimulator vsens("p54-vsens", def.start_time_ns, 42ULL);
    assert(vsens.register_from_facility(fac).ok());

    for (int s = 0; s < 45; ++s) {
        (void)inj.step_by(2.0);
        const auto effects = inj.world_effects();
        const auto h_haz = hazards_from_world_effects(effects);
        humans.step(2.0, h_haz);

        auto stim = humans.export_to_stimulus();
        stim = apply_event_effects_to_stimulus(stim, effects);
        const auto frames = vsens.step(2.0, stim);
        assert(!frames.empty());
    }

    const auto m_end = humans.metrics();
    assert(m_end.room_transitions_count > 0U);
    assert(m_end.evacuated_count > 0U);
    assert(m_end.bus_published_count > 0U);
    assert(bus.dispatch_pending() > 0U);

    // Deterministic reset + replay
    humans.reset();
    assert(humans.metrics().evacuated_count == 0U);
    assert(humans.metrics().room_transitions_count == 0U);
    const auto snap1 = humans.agents();
    humans.step(2.0, HumanHazardInputs{});
    const auto after1 = humans.agents();
    humans.reset();
    humans.step(2.0, HumanHazardInputs{});
    assert(humans.agents() == after1);
    assert(humans.agents() != snap1 || m0.total_agents == 0U);

    // TSan concurrent stepping & reading
    std::thread driver([&]() {
        for (int i = 0; i < 25; ++i) {
            humans.step(0.2, HumanHazardInputs{});
        }
    });
    std::thread observer([&]() {
        for (int i = 0; i < 25; ++i) {
            (void)humans.metrics();
            (void)humans.export_to_stimulus();
            (void)humans.agents();
        }
    });
    driver.join();
    observer.join();
}

} // namespace

int main() {
    test_all_16_behaviors_and_8_roles();
    test_full_scenario_event_sensor_closed_loop_and_tsan();
    std::cout << "phase5_4_human_behavior_test: ALL PASSED\n";
    return 0;
}
