#include "firevision/digital_twin/visualizers/decision_renderer.hpp"
#include "firevision/sensors/ai_decision_engine.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <thread>

namespace {

using namespace firevision;
using namespace firevision::digital_twin;
using namespace firevision::sensors;

void test_live_decision_routes_isolations_and_replan_diff() {
    AiDecisionEngine engine;
    DecisionRenderer renderer("decision-viz-test");
    auto scoped = engine.register_sink_scoped(&renderer);

    auto make_node = [](std::uint64_t nid, std::uint64_t rid, DecisionNodeKind kind,
                        geometry::Point3D pos, bool is_exit, bool has_act,
                        IsolationActuatorKind act_kind) {
        DecisionGraphNode n;
        n.node_id = nid;
        n.room_id = domain::ids::RoomId{rid};
        n.floor_id = domain::ids::FloorId{1U};
        n.zone_id = domain::ids::ZoneId{1U};
        n.kind = kind;
        n.position = pos;
        n.is_exit = is_exit;
        n.has_isolation_actuator = has_act;
        n.actuator_kind = act_kind;
        n.infra_id = 7000U + nid;
        if (is_exit) {
            n.exit_id = domain::ids::ExitId{800U + nid};
        }
        return n;
    };

    const auto n1 = make_node(1U, 101U, DecisionNodeKind::Room, {0.0, 0.0, 0.0}, false, true,
                              IsolationActuatorKind::HvacSmokeDamper);
    const auto n2 = make_node(2U, 102U, DecisionNodeKind::Corridor, {5.0, 0.0, 0.0}, false, true,
                              IsolationActuatorKind::FireDoor);
    const auto n3 = make_node(3U, 103U, DecisionNodeKind::Corridor, {0.0, 8.0, 0.0}, false, false,
                              IsolationActuatorKind::FireDoor);
    const auto n4 = make_node(4U, 104U, DecisionNodeKind::ExitExterior, {10.0, 0.0, 0.0}, true, false,
                              IsolationActuatorKind::FireDoor);
    const auto n5 = make_node(5U, 105U, DecisionNodeKind::ExitExterior, {8.0, 12.0, 0.0}, true, false,
                              IsolationActuatorKind::FireDoor);

    for (const auto& n : {n1, n2, n3, n4, n5}) {
        engine.add_node(n);
        renderer.register_node(n);
    }

    auto make_edge = [](std::uint64_t eid, std::uint64_t u, std::uint64_t v, double dist) {
        DecisionGraphEdge e;
        e.edge_id = eid;
        e.from_node = u;
        e.to_node = v;
        e.distance_m = dist;
        return e;
    };

    engine.add_edge(make_edge(10U, 1U, 2U, 5.0));
    engine.add_edge(make_edge(11U, 2U, 4U, 5.0));
    engine.add_edge(make_edge(12U, 1U, 3U, 8.0));
    engine.add_edge(make_edge(13U, 3U, 5U, 9.0));

    // Seed an occupant in room 101 so evacuation routes are generated
    OccupancyIntelligenceSnapshot occ;
    TrackedEntityRecord rec;
    rec.track_id = 1U;
    rec.role = TrackedPersonRole::Disabled;
    rec.floor_id = domain::ids::FloorId{1U};
    rec.zone_id = domain::ids::ZoneId{1U};
    rec.room_id = domain::ids::RoomId{101U};
    rec.confidence = 0.95;
    occ.tracks.push_back(rec);
    assert(engine.on_occupancy_updated(occ).ok());

    // Attach command suggestion via AI Risk Assessment sink
    BuildingRiskAssessment risk;
    CommandSuggestion cmd;
    cmd.suggestion_id = 55U;
    cmd.floor_id = domain::ids::FloorId{1U};
    cmd.room_id = domain::ids::RoomId{101U};
    cmd.command_text = "Evacuate North Ward";
    risk.command_suggestions.push_back(cmd);
    assert(renderer.on_risk_assessed(risk).ok());

    const auto p1 = engine.compute_plan(domain::ids::BuildingId{1U});
    assert(p1.ok());

    const DecisionRenderFrame f1 =
        renderer.build_decision_visuals(time::Timestamp{1000000000ULL, time::ClockDomain::Steady}, 0.1);
    assert(f1.best_route_count >= 1U);
    assert(f1.safe_route_count >= 1U);
    assert(!f1.best_route_lines.empty());
    assert(!f1.safe_route_lines.empty());
    assert(!f1.safe_shield_meshes.empty());
    assert(f1.command_suggestion_count == 1U);

    // Block corridor edge 10 and inject smoke/heat hazard to trigger dynamic replan + isolation
    assert(engine.set_edge_blocked(10U, true, "Flashover imminent"));

    BuildingHazardSnapshot haz;
    haz.building_id = domain::ids::BuildingId{1U};
    RoomHazardAssessment rh;
    rh.room_id = domain::ids::RoomId{102U};
    rh.floor_id = domain::ids::FloorId{1U};
    rh.zone_id = domain::ids::ZoneId{1U};
    rh.smoke_score = 0.85;
    rh.heat_score = 0.78;
    rh.hazard_score = 0.90;
    haz.room_assessments.push_back(rh);
    assert(engine.on_hazard_updated(haz).ok());

    const auto p2 = engine.compute_plan(domain::ids::BuildingId{1U}, true,
                                        ReplanTriggerReason::BlockedRouteDetected);
    assert(p2.ok());

    const DecisionRenderFrame f2 =
        renderer.build_decision_visuals(time::Timestamp{2000000000ULL, time::ClockDomain::Steady}, 0.4);
    assert(f2.blocked_route_count >= 1U);
    assert(!f2.blocked_route_lines.empty());
    assert(!f2.blocked_marker_meshes.empty());
    assert(f2.replan_diff_count >= 1U);
    assert(!f2.replan_diff_lines.empty());
    assert(!f2.replan_badge_meshes.empty());
}

void test_all_isolation_actuators_filters_and_thread_safety() {
    DecisionRenderer renderer("decision-iso-test");

    BuildingDecisionPlan plan;
    plan.plan_revision = 2U;
    const std::vector<IsolationActuatorKind> kinds = {
        IsolationActuatorKind::FireDoor,
        IsolationActuatorKind::HvacSmokeDamper,
        IsolationActuatorKind::ElectricalBreaker,
        IsolationActuatorKind::GasShutoffValve,
        IsolationActuatorKind::WaterMainValve,
    };
    for (std::size_t i = 0U; i < kinds.size(); ++i) {
        IsolationDirective dir;
        dir.directive_id = 100U + static_cast<std::uint64_t>(i);
        dir.actuator_kind = kinds[i];
        dir.target_room_id = domain::ids::RoomId{200U + static_cast<std::uint64_t>(i)};
        dir.isolate_now = true;
        plan.isolation_directives.push_back(dir);
        renderer.set_room_position(200U + static_cast<std::uint64_t>(i),
                                   (i == 4U) ? 2U : 1U,
                                   {static_cast<double>(i) * 3.0, 2.0, 0.0});
    }
    assert(renderer.on_decision_plan_updated(plan).ok());

    const DecisionRenderFrame full =
        renderer.build_decision_visuals(time::Timestamp{3000ULL, time::ClockDomain::Steady}, 0.0);
    assert(full.isolation_count == 5U);
    assert(full.isolation_meshes.size() == 5U);

    // Floor filter removes floor 2 item (only 4 left)
    renderer.set_floor_filter(1U);
    const DecisionRenderFrame floor1 =
        renderer.build_decision_visuals(time::Timestamp{3000ULL, time::ClockDomain::Steady}, 0.0);
    assert(floor1.isolation_count == 4U);

    renderer.set_floor_filter(std::nullopt);
    renderer.set_layer_toggles(false, false, false);
    const DecisionRenderFrame toggled =
        renderer.build_decision_visuals(time::Timestamp{3000ULL, time::ClockDomain::Steady}, 0.0);
    assert(toggled.best_route_count == 0U);
    assert(toggled.safe_route_count == 0U);
    assert(toggled.blocked_route_count == 0U);

    // Copy & TSan checks
    std::thread writer([&]() {
        for (std::uint64_t k = 1U; k <= 50U; ++k) {
            plan.plan_sequence = k;
            assert(renderer.on_decision_plan_updated(plan).ok());
        }
    });
    std::thread reader([&]() {
        for (std::uint64_t k = 0U; k < 50U; ++k) {
            const DecisionRenderFrame f = renderer.build_decision_visuals(
                time::Timestamp{k * 1000ULL, time::ClockDomain::Steady}, 0.5);
            assert(f.isolation_count == 5U);
        }
    });
    writer.join();
    reader.join();

    const DecisionRenderFrame copy_test(full);
    DecisionRenderFrame assign_test;
    assign_test = copy_test;
    assert(assign_test.isolation_count == full.isolation_count);
}

} // namespace

int main() {
    test_live_decision_routes_isolations_and_replan_diff();
    test_all_isolation_actuators_filters_and_thread_safety();
    std::cout << "phase4_7_decision_renderer_test: ALL PASSED\n";
    return 0;
}
