#include <cassert>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "firevision/mission/mission.hpp"

using namespace firevision;
using namespace firevision::mission;
using namespace firevision::mission::routing;

namespace {

class CustomUniformCostStrategy final : public IRouteCostStrategy {
public:
    [[nodiscard]] std::string strategy_name() const override {
        return "CustomUniformCostStrategy";
    }

    [[nodiscard]] RouteEdgeCostResult evaluate_edge(
        const sensors::DecisionGraphEdge& edge,
        const sensors::DecisionGraphNode& /*from_node*/,
        const sensors::DecisionGraphNode& /*to_node*/,
        const RouteEdgeHazardContext& /*hazard_context*/,
        const RouteRequest& /*request*/,
        double /*elapsed_s*/) const override {
        RouteEdgeCostResult r{};
        r.passable = !edge.manual_blocked;
        r.cost = 1.0;
        r.travel_time_s = 2.0;
        r.exposure_risk = 0.05;
        return r;
    }

    [[nodiscard]] double heuristic(
        const sensors::DecisionGraphNode& /*from_node*/,
        const sensors::DecisionGraphNode& /*to_node*/) const noexcept override {
        return 0.0;
    }
};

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
        n.kind = sensors::DecisionNodeKind::ExitExterior;
    }
    return n;
}

[[nodiscard]] sensors::DecisionGraphEdge make_edge(
    std::uint64_t eid,
    std::uint64_t u,
    std::uint64_t v,
    double dist_m,
    bool blocked = false) {
    sensors::DecisionGraphEdge e{};
    e.edge_id = eid;
    e.from_node = u;
    e.to_node = v;
    e.distance_m = dist_m;
    e.bidirectional = true;
    e.manual_blocked = blocked;
    return e;
}

void test_astar_dijkstra_hazard_avoidance_and_backup() {
    // Diamond-like building graph:
    // 1 (start) -> 2 (short, smoky/untenable) -> 4 (exit)
    // 1 (start) -> 3 (clean) -> 4 (exit)
    // 1 (start) -> 5 (slightly longer clean) -> 4 (exit)
    const std::vector<sensors::DecisionGraphNode> nodes{
        make_node(1U, 101U, 0.0, 0.0, false),
        make_node(2U, 102U, 5.0, 0.0, false),
        make_node(3U, 103U, 5.0, 10.0, false),
        make_node(4U, 104U, 10.0, 0.0, true),
        make_node(5U, 105U, 5.0, -15.0, false),
    };
    const std::vector<sensors::DecisionGraphEdge> edges{
        make_edge(1U, 1U, 2U, 5.0),
        make_edge(2U, 2U, 4U, 5.0),
        make_edge(3U, 1U, 3U, 11.0),
        make_edge(4U, 3U, 4U, 11.0),
        make_edge(5U, 1U, 5U, 16.0),
        make_edge(6U, 5U, 4U, 16.0),
    };

    sensors::RoomHazardAssessment h102{};
    h102.room_id = domain::ids::RoomId{102U};
    h102.smoke_score = 0.90;
    h102.heat_score = 0.88;
    h102.hazard_score = 0.90;
    h102.tenable = false;

    const std::vector<sensors::RoomHazardAssessment> hazards{h102};

    SafeRoutePlanner planner{};
    RouteRequest req{};
    req.request_id = 10U;
    req.mission_id = MissionID{50U};
    req.source_node_id = 1U;
    req.target_node_id = 4U;
    req.route_kind = MissionRouteKind::EvacuationRoute;
    req.algorithm = RouteAlgorithm::AStar;
    req.require_backup = true;
    req.timestamp = time::Timestamp(1'000'000'000ULL, time::ClockDomain::Steady);

    const RouteResult astar_res = planner.plan_route(req, nodes, edges, hazards);
    assert(astar_res.found);
    assert(astar_res.primary_route.passable);
    // Must avoid untenable node 2 and pick 1 -> 3 -> 4
    assert((astar_res.primary_route.waypoint_nodes == std::vector<std::uint64_t>{1U, 3U, 4U}));
    // Backup must exist and pick 1 -> 5 -> 4
    assert(astar_res.backup_route.has_value());
    assert((astar_res.backup_route->waypoint_nodes == std::vector<std::uint64_t>{1U, 5U, 4U}));
    assert(MissionValidator::validate_decision(astar_res.decision).valid);

    // Dijkstra must agree on optimal primary path
    req.algorithm = RouteAlgorithm::Dijkstra;
    const RouteResult dijk_res = planner.plan_route(req, nodes, edges, hazards);
    assert(dijk_res.found);
    assert(dijk_res.primary_route.waypoint_nodes == astar_res.primary_route.waypoint_nodes);

    // allow_any_exit mode
    RouteRequest exit_req = req;
    exit_req.target_node_id = 0U;
    exit_req.allow_any_exit = true;
    const RouteResult any_exit = planner.plan_route(exit_req, nodes, edges, hazards);
    assert(any_exit.found);
    assert(any_exit.primary_route.target_node_id == 4U);

    // FirefighterRoute can traverse untenable room 102 when collapse_risk < 0.85,
    // unless collapse_risk >= 0.85 or manual_blocked
    RouteRequest ff_req = req;
    ff_req.route_kind = MissionRouteKind::FirefighterRoute;
    ff_req.require_backup = false;
    auto blocked_hazards = hazards;
    blocked_hazards[0].collapse_risk = 0.90;
    const RouteResult ff_res = planner.plan_route(ff_req, nodes, edges, blocked_hazards);
    assert(ff_res.found);
    assert((ff_res.primary_route.waypoint_nodes == std::vector<std::uint64_t>{1U, 3U, 4U}));
}

void test_no_route_and_strategy_swap() {
    const std::vector<sensors::DecisionGraphNode> nodes{
        make_node(1U, 1U, 0.0, 0.0, false),
        make_node(2U, 2U, 10.0, 0.0, true),
    };
    const std::vector<sensors::DecisionGraphEdge> edges{
        make_edge(1U, 1U, 2U, 10.0, true), // manually blocked
    };

    SafeRoutePlanner planner{};
    RouteRequest req{};
    req.request_id = 20U;
    req.source_node_id = 1U;
    req.target_node_id = 2U;
    req.timestamp = time::Timestamp(2'000'000'000ULL, time::ClockDomain::Steady);

    const RouteResult blocked = planner.plan_route(req, nodes, edges, {});
    assert(!blocked.found);
    assert(!blocked.primary_route.passable);
    assert(!blocked.failure_reason.empty());
    assert(MissionValidator::validate_decision(blocked.decision).valid);

    planner.set_strategy(std::make_unique<CustomUniformCostStrategy>());
    assert(planner.strategy().strategy_name() == "CustomUniformCostStrategy");
    const std::vector<sensors::DecisionGraphEdge> open_edges{
        make_edge(1U, 1U, 2U, 10.0, false),
    };
    const RouteResult custom_res = planner.plan_route(req, nodes, open_edges, {});
    assert(custom_res.found);
    assert(custom_res.decision.decision_source == "CustomUniformCostStrategy");
}

void test_200_node_grid_performance() {
    std::vector<sensors::DecisionGraphNode> nodes;
    std::vector<sensors::DecisionGraphEdge> edges;
    nodes.reserve(200U);
    for (std::uint64_t y = 0U; y < 10U; ++y) {
        for (std::uint64_t x = 0U; x < 20U; ++x) {
            const std::uint64_t id = (y * 20U) + x + 1U;
            nodes.push_back(make_node(
                id,
                id,
                static_cast<double>(x) * 4.0,
                static_cast<double>(y) * 4.0,
                id == 200U));
        }
    }
    std::uint64_t eid = 1U;
    for (std::uint64_t y = 0U; y < 10U; ++y) {
        for (std::uint64_t x = 0U; x < 20U; ++x) {
            const std::uint64_t id = (y * 20U) + x + 1U;
            if (x + 1U < 20U) {
                edges.push_back(make_edge(eid++, id, id + 1U, 4.0));
            }
            if (y + 1U < 10U) {
                edges.push_back(make_edge(eid++, id, id + 20U, 4.0));
            }
        }
    }

    SafeRoutePlanner planner{};
    RouteRequest req{};
    req.request_id = 30U;
    req.source_node_id = 1U;
    req.target_node_id = 200U;
    req.algorithm = RouteAlgorithm::AStar;
    req.timestamp = time::Timestamp(3'000'000'000ULL, time::ClockDomain::Steady);

    const auto t0 = std::chrono::steady_clock::now();
    const RouteResult res = planner.plan_route(req, nodes, edges, {});
    const auto t1 = std::chrono::steady_clock::now();
    const auto elapsed_us =
        std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

    assert(res.found);
    assert(res.primary_route.waypoint_nodes.front() == 1U);
    assert(res.primary_route.waypoint_nodes.back() == 200U);
    assert(elapsed_us < 50'000);
    (void)elapsed_us;
}

} // namespace

int main() {
    test_astar_dijkstra_hazard_avoidance_and_backup();
    test_no_route_and_strategy_swap();
    test_200_node_grid_performance();
    std::cout << "phase6_4_safe_route_planner_test: ALL PASSED\n";
    return 0;
}
