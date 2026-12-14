#include <cassert>
#include <chrono>
#include <iostream>
#include <set>
#include <vector>

#include "firevision/mission/mission.hpp"

using namespace firevision;
using namespace firevision::mission;
using namespace firevision::mission::planner;

namespace {

[[nodiscard]] sensors::DecisionGraphNode make_node(
    std::uint64_t nid,
    std::uint64_t rid,
    double x,
    double y,
    bool is_exit = false) {
    sensors::DecisionGraphNode n{};
    n.node_id = nid;
    n.room_id = domain::ids::RoomId{rid};
    n.floor_id = domain::ids::FloorId{1U};
    n.position = geometry::Point3D{x, y, 0.0};
    n.is_exit = is_exit;
    if (is_exit) {
        n.exit_id = domain::ids::ExitId{rid};
    }
    return n;
}

[[nodiscard]] sensors::DecisionGraphEdge make_edge(
    std::uint64_t eid,
    std::uint64_t u,
    std::uint64_t v,
    double dist_m) {
    sensors::DecisionGraphEdge e{};
    e.edge_id = eid;
    e.from_node = u;
    e.to_node = v;
    e.distance_m = dist_m;
    e.bidirectional = true;
    return e;
}

void test_all_nine_mission_kinds_and_dag() {
    MissionInputSnapshot input{};
    input.building_id = domain::ids::BuildingId{1U};
    input.bsm_version = 4U;
    input.simulation_tick = 120U;
    input.timestamp = time::Timestamp(1'000'000'000ULL, time::ClockDomain::Steady);

    input.graph_nodes = {
        make_node(1U, 100U, 0.0, 0.0, true),   // Staging / Exit
        make_node(2U, 101U, 10.0, 0.0, false), // Room 101
        make_node(3U, 102U, 20.0, 0.0, false), // Room 102
        make_node(4U, 103U, 30.0, 0.0, false), // Room 103
        make_node(5U, 104U, 40.0, 0.0, false), // Room 104
    };
    input.graph_edges = {
        make_edge(1U, 1U, 2U, 10.0),
        make_edge(2U, 2U, 3U, 10.0),
        make_edge(3U, 3U, 4U, 10.0),
        make_edge(4U, 4U, 5U, 10.0),
    };

    // Victims triggering Search (missing), Rescue + Medical (trapped + high medical), Evacuation (medium)
    VictimProfile v_missing{};
    v_missing.victim_id = domain::ids::OccupantId{1U};
    v_missing.room_id = domain::ids::RoomId{101U};
    v_missing.missing = true;

    VictimProfile v_rescue_med{};
    v_rescue_med.victim_id = domain::ids::OccupantId{2U};
    v_rescue_med.room_id = domain::ids::RoomId{102U};
    v_rescue_med.trapped = true;
    v_rescue_med.medical_severity = 0.80;

    VictimProfile v_evac{};
    v_evac.victim_id = domain::ids::OccupantId{3U};
    v_evac.room_id = domain::ids::RoomId{103U};
    v_evac.smoke_density = 0.40;
    v_evac.temperature_k = 340.0;
    v_evac.medical_severity = 0.25;

    input.victims = {v_missing, v_rescue_med, v_evac};

    // Room hazards triggering Suppression (>=0.65), Containment (>=0.45), Monitor (>=0.15), Recon (low confidence)
    sensors::RoomHazardAssessment h_sup{};
    h_sup.room_id = domain::ids::RoomId{102U};
    h_sup.hazard_score = 0.85;
    h_sup.tenable = false;
    h_sup.confidence = 0.95;

    sensors::RoomHazardAssessment h_cont{};
    h_cont.room_id = domain::ids::RoomId{103U};
    h_cont.hazard_score = 0.50;
    h_cont.confidence = 0.92;

    sensors::RoomHazardAssessment h_mon{};
    h_mon.room_id = domain::ids::RoomId{104U};
    h_mon.hazard_score = 0.22;
    h_mon.confidence = 0.90;

    sensors::RoomHazardAssessment h_recon{};
    h_recon.room_id = domain::ids::RoomId{101U};
    h_recon.hazard_score = 0.30;
    h_recon.confidence = 0.50; // < 0.70 triggers Recon

    input.hazard_assessments = {h_sup, h_cont, h_mon, h_recon};

    // Zone triggering Isolation
    MissionZone z{};
    z.zone_id = domain::ids::ZoneId{1U};
    z.floor_id = domain::ids::FloorId{1U};
    z.room_ids = {domain::ids::RoomId{102U}};
    z.hazard_score = 0.75;
    z.isolated = false;
    input.zones.push_back(z);

    // Responders
    for (std::uint64_t i = 1U; i <= 12U; ++i) {
        ResponderProfile r{};
        r.responder_id = domain::ids::FirefighterId{i};
        r.callsign = "FF-" + std::to_string(i);
        r.scba_pressure_bar = 290.0;
        r.scba_remaining_s = 1800.0;
        r.rit_capable = true;
        input.responders.push_back(r);
    }

    MissionPlanner planner{};
    const MissionPlanOutput out = planner.plan(input);
    assert(out.snapshot != nullptr);
    assert(out.validation_report.valid);
    assert(out.planner_state.initialized);
    assert(out.planner_state.versions.snapshot_version == 1U);
    assert(planner.latest_snapshot() == out.snapshot);

    std::set<MissionKind> kinds;
    bool saw_medical_child = false;
    for (const auto& m : out.snapshot->mission_list) {
        kinds.insert(m.kind);
        if (m.kind == MissionKind::Medical && m.parent_mission_id.is_valid()) {
            saw_medical_child = true;
        }
    }
    assert(kinds.size() == kMissionKindCount);
    assert(saw_medical_child);
    (void)saw_medical_child;
    assert(!out.snapshot->assignments.empty());
    assert(!out.snapshot->route_plans.empty());
    assert(!out.snapshot->decision_evidence.empty());

    // Second plan increments snapshot_version atomically
    input.simulation_tick = 121U;
    const MissionPlanOutput out2 = planner.plan(input);
    assert(out2.planner_state.versions.snapshot_version == 2U);
    assert(planner.latest_snapshot() == out2.snapshot);
}

void test_scale_500_missions_cap() {
    MissionInputSnapshot input{};
    input.bsm_version = 10U;
    input.timestamp = time::Timestamp(2'000'000'000ULL, time::ClockDomain::Steady);
    input.graph_nodes = {make_node(1U, 1U, 0.0, 0.0, true), make_node(2U, 2U, 10.0, 0.0, false)};
    input.graph_edges = {make_edge(1U, 1U, 2U, 10.0)};

    input.victims.reserve(1000U);
    for (std::uint64_t i = 1U; i <= 1000U; ++i) {
        VictimProfile v{};
        v.victim_id = domain::ids::OccupantId{i};
        v.room_id = domain::ids::RoomId{2U};
        v.smoke_density = 0.5;
        input.victims.push_back(v);
    }

    MissionPlanner planner{};
    const auto t0 = std::chrono::steady_clock::now();
    const MissionPlanOutput out = planner.plan(input);
    const auto t1 = std::chrono::steady_clock::now();
    const auto elapsed_us =
        std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

    assert(out.snapshot != nullptr);
    assert(out.validation_report.valid);
    assert(out.snapshot->mission_list.size() == 500U);
    assert(elapsed_us < 100'000);
    (void)elapsed_us;
}

} // namespace

int main() {
    test_all_nine_mission_kinds_and_dag();
    test_scale_500_missions_cap();
    std::cout << "phase6_5_mission_planner_test: ALL PASSED\n";
    return 0;
}
