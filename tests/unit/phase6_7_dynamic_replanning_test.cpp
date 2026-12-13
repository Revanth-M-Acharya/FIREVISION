#include <cassert>
#include <iostream>
#include <vector>

#include "firevision/mission/mission.hpp"

using namespace firevision;
using namespace firevision::mission;
using namespace firevision::mission::replanning;

namespace {

[[nodiscard]] MissionInputSnapshot make_base_input() {
    MissionInputSnapshot in{};
    in.building_id = domain::ids::BuildingId{1U};
    in.bsm_version = 1U;
    in.simulation_tick = 10U;
    in.timestamp = time::Timestamp(1'000'000'000ULL, time::ClockDomain::Steady);

    sensors::DecisionGraphNode n1{};
    n1.node_id = 1U;
    n1.room_id = domain::ids::RoomId{100U};
    n1.is_exit = true;
    sensors::DecisionGraphNode n2{};
    n2.node_id = 2U;
    n2.room_id = domain::ids::RoomId{101U};
    n2.position = geometry::Point3D{10.0, 0.0, 0.0};
    in.graph_nodes = {n1, n2};

    sensors::DecisionGraphEdge e1{};
    e1.edge_id = 1U;
    e1.from_node = 1U;
    e1.to_node = 2U;
    e1.distance_m = 10.0;
    in.graph_edges = {e1};

    VictimProfile v1{};
    v1.victim_id = domain::ids::OccupantId{1U};
    v1.room_id = domain::ids::RoomId{101U};
    v1.smoke_density = 0.35;
    v1.temperature_k = 335.0;
    in.victims = {v1};

    sensors::RoomHazardAssessment h101{};
    h101.room_id = domain::ids::RoomId{101U};
    h101.hazard_score = 0.25;
    h101.confidence = 0.92;
    in.hazard_assessments = {h101};

    for (std::uint64_t i = 1U; i <= 4U; ++i) {
        ResponderProfile r{};
        r.responder_id = domain::ids::FirefighterId{i};
        r.callsign = "FF-" + std::to_string(i);
        r.scba_pressure_bar = 290.0;
        r.scba_remaining_s = 1800.0;
        r.rit_capable = true;
        in.responders.push_back(r);
    }
    return in;
}

void test_noop_triggers_diffs_and_replay_lock() {
    planner::MissionPlanner planner{};
    const MissionInputSnapshot prev_in = make_base_input();
    const planner::MissionPlanOutput initial = planner.plan(prev_in);
    assert(initial.snapshot != nullptr);
    assert(initial.validation_report.valid);

    DynamicReplanningEngine replanner{};

    // 1. Sub-threshold delta -> no replan
    MissionInputSnapshot minor_delta = prev_in;
    minor_delta.bsm_version = 2U;
    minor_delta.hazard_assessments[0].hazard_score = 0.27;
    const ReplanResult noop = replanner.evaluate_and_replan(
        prev_in, minor_delta, *initial.snapshot, planner);
    assert(!noop.replan_triggered);
    assert(!noop.replay_locked);
    assert(noop.triggers.empty());
    assert(MissionValidator::validate_decision(noop.decision).valid);

    // 2. Multi-trigger delta: FireSpread + ExplosionOrCollapse + VictimMovement + RouteBlocked +
    //    SensorConfidenceChange + FirefighterUnavailable
    MissionInputSnapshot major_delta = prev_in;
    major_delta.bsm_version = 3U;
    major_delta.simulation_tick = 20U;
    major_delta.timestamp = time::Timestamp(2'000'000'000ULL, time::ClockDomain::Steady);
    major_delta.hazard_assessments[0].hazard_score = 0.90;
    major_delta.hazard_assessments[0].collapse_risk = 0.92;
    major_delta.hazard_assessments[0].tenable = false;
    major_delta.hazard_assessments[0].confidence = 0.60;
    major_delta.victims[0].trapped = true;
    major_delta.graph_edges[0].manual_blocked = true;
    if (!initial.snapshot->assignments.empty()) {
        const auto primary_id = initial.snapshot->assignments[0].primary_firefighter_id;
        for (auto& r : major_delta.responders) {
            if (r.responder_id == primary_id) {
                r.current_status = sensors::FirefighterMissionStatus::EmergencyMayday;
            }
        }
    }

    const ReplanResult replan = replanner.evaluate_and_replan(
        prev_in, major_delta, *initial.snapshot, planner);
    assert(replan.replan_triggered);
    assert(!replan.replay_locked);
    assert(replan.triggers.size() >= 4U);
    assert(replan.updated_snapshot != nullptr);
    assert(replan.validation_report.valid);
    assert(!replan.diffs.empty());
    assert(MissionValidator::validate_decision(replan.decision).valid);

    // 3. ReplayMode lockout
    replanner.set_replay_mode(true);
    assert(replanner.is_replay_mode());
    const ReplanResult locked = replanner.evaluate_and_replan(
        prev_in, major_delta, *initial.snapshot, planner);
    assert(locked.replay_locked);
    assert(!locked.replan_triggered);
    assert(MissionValidator::validate_decision(locked.decision).valid);
}

} // namespace

int main() {
    test_noop_triggers_diffs_and_replay_lock();
    std::cout << "phase6_7_dynamic_replanning_test: ALL PASSED\n";
    return 0;
}
