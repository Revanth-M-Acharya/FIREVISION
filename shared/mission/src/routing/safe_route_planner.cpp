#include "firevision/mission/routing/safe_route_planner.hpp"

#include <algorithm>
#include <limits>
#include <queue>
#include <sstream>
#include <unordered_map>

namespace firevision::mission::routing {
namespace {

struct QueueEntry {
    double f_score{0.0};
    double g_score{0.0};
    std::size_t node_idx{0U};

    [[nodiscard]] bool operator>(const QueueEntry& other) const noexcept {
        if (f_score != other.f_score) {
            return f_score > other.f_score;
        }
        return node_idx > other.node_idx;
    }
};

struct SolverOutput {
    bool found{false};
    sensors::RouteRecommendation route{};
    std::vector<std::uint64_t> supporting_hazards{};
};

[[nodiscard]] sensors::RouteProfile to_sensor_profile(MissionRouteKind kind) noexcept {
    switch (kind) {
        case MissionRouteKind::PrimaryRoute:
        case MissionRouteKind::EvacuationRoute:
        case MissionRouteKind::VictimRoute:
            return sensors::RouteProfile::SafestMinHazard;
        case MissionRouteKind::BackupRoute:
        case MissionRouteKind::EmergencyRoute:
            return sensors::RouteProfile::FastestDirect;
        case MissionRouteKind::FirefighterRoute:
            return sensors::RouteProfile::FirefighterTactical;
    }
    return sensors::RouteProfile::SafestMinHazard;
}

[[nodiscard]] SolverOutput solve_graph(
    const IRouteCostStrategy& strategy,
    const RouteRequest& request,
    const std::vector<sensors::DecisionGraphNode>& nodes,
    const std::vector<sensors::DecisionGraphEdge>& edges,
    const std::unordered_map<std::uint64_t, const sensors::RoomHazardAssessment*>& hazard_by_room) {
    SolverOutput out{};
    out.route.route_id = request.request_id;
    out.route.source_node_id = request.source_node_id;
    out.route.target_node_id = request.target_node_id;
    out.route.profile = to_sensor_profile(request.route_kind);
    out.route.status = sensors::RouteEvaluationStatus::NoRouteAvailable;
    out.route.passable = false;

    if (nodes.empty()) {
        return out;
    }

    std::unordered_map<std::uint64_t, std::size_t> idx_by_node_id;
    idx_by_node_id.reserve(nodes.size());
    for (std::size_t i = 0U; i < nodes.size(); ++i) {
        idx_by_node_id[nodes[i].node_id] = i;
    }

    const auto src_it = idx_by_node_id.find(request.source_node_id);
    if (src_it == idx_by_node_id.end()) {
        return out;
    }
    const std::size_t src_idx = src_it->second;
    out.route.source_room_id = nodes[src_idx].room_id;

    std::size_t dst_idx = nodes.size();
    if (!request.allow_any_exit) {
        const auto dst_it = idx_by_node_id.find(request.target_node_id);
        if (dst_it == idx_by_node_id.end()) {
            return out;
        }
        dst_idx = dst_it->second;
        out.route.target_exit_id = nodes[dst_idx].exit_id;
    }

    // Build adjacency list (forward + reverse for bidirectional edges)
    struct AdjEdge {
        std::size_t to_idx{0U};
        const sensors::DecisionGraphEdge* edge{nullptr};
    };
    std::vector<std::vector<AdjEdge>> adj(nodes.size());
    for (const auto& e : edges) {
        const auto u_it = idx_by_node_id.find(e.from_node);
        const auto v_it = idx_by_node_id.find(e.to_node);
        if (u_it == idx_by_node_id.end() || v_it == idx_by_node_id.end()) {
            continue;
        }
        adj[u_it->second].push_back(AdjEdge{v_it->second, &e});
        if (e.bidirectional) {
            adj[v_it->second].push_back(AdjEdge{u_it->second, &e});
        }
    }

    const double inf = std::numeric_limits<double>::infinity();
    std::vector<double> g_score(nodes.size(), inf);
    std::vector<double> elapsed_at(nodes.size(), 0.0);
    std::vector<std::size_t> parent_node(nodes.size(), nodes.size());
    std::vector<const sensors::DecisionGraphEdge*> parent_edge(nodes.size(), nullptr);
    std::vector<RouteEdgeCostResult> parent_cost(nodes.size());
    std::vector<bool> closed(nodes.size(), false);

    g_score[src_idx] = 0.0;
    std::priority_queue<QueueEntry, std::vector<QueueEntry>, std::greater<QueueEntry>> pq;
    const double h0 = (!request.allow_any_exit && request.algorithm == RouteAlgorithm::AStar)
                          ? strategy.heuristic(nodes[src_idx], nodes[dst_idx])
                          : 0.0;
    pq.push(QueueEntry{h0, 0.0, src_idx});

    std::size_t goal_idx = nodes.size();
    while (!pq.empty()) {
        const QueueEntry cur = pq.top();
        pq.pop();

        if (closed[cur.node_idx]) {
            continue;
        }
        closed[cur.node_idx] = true;

        const bool is_goal = request.allow_any_exit
                                 ? (nodes[cur.node_idx].is_exit || nodes[cur.node_idx].is_refuge)
                                 : (cur.node_idx == dst_idx);
        if (is_goal) {
            goal_idx = cur.node_idx;
            break;
        }

        for (const auto& ae : adj[cur.node_idx]) {
            if (closed[ae.to_idx]) {
                continue;
            }
            RouteEdgeHazardContext hctx{};
            const auto hit = hazard_by_room.find(nodes[ae.to_idx].room_id.value());
            if (hit != hazard_by_room.end() && hit->second != nullptr) {
                const auto* h = hit->second;
                hctx.smoke_score = h->smoke_score;
                hctx.heat_score = h->heat_score;
                hctx.co_score = h->co_score;
                hctx.collapse_risk = h->collapse_risk;
                hctx.hazard_score = h->hazard_score;
                hctx.tenable = h->tenable;
            }

            const RouteEdgeCostResult ec = strategy.evaluate_edge(
                *ae.edge,
                nodes[cur.node_idx],
                nodes[ae.to_idx],
                hctx,
                request,
                elapsed_at[cur.node_idx]);
            if (!ec.passable) {
                continue;
            }

            const double tentative_g = g_score[cur.node_idx] + ec.cost;
            if (tentative_g < g_score[ae.to_idx]) {
                g_score[ae.to_idx] = tentative_g;
                elapsed_at[ae.to_idx] = elapsed_at[cur.node_idx] + ec.travel_time_s;
                parent_node[ae.to_idx] = cur.node_idx;
                parent_edge[ae.to_idx] = ae.edge;
                parent_cost[ae.to_idx] = ec;
                const double h = (!request.allow_any_exit && request.algorithm == RouteAlgorithm::AStar)
                                     ? strategy.heuristic(nodes[ae.to_idx], nodes[dst_idx])
                                     : 0.0;
                pq.push(QueueEntry{tentative_g + h, tentative_g, ae.to_idx});
            }
        }
    }

    if (goal_idx == nodes.size()) {
        return out;
    }

    // Reconstruct path
    std::vector<std::size_t> rev_nodes;
    for (std::size_t cur = goal_idx; cur < nodes.size(); cur = parent_node[cur]) {
        rev_nodes.push_back(cur);
        if (cur == src_idx) {
            break;
        }
    }
    std::reverse(rev_nodes.begin(), rev_nodes.end());

    out.found = true;
    out.route.passable = true;
    out.route.target_node_id = nodes[goal_idx].node_id;
    out.route.target_exit_id = nodes[goal_idx].exit_id;

    double total_dist = 0.0;
    double total_time = 0.0;
    double max_hazard = 0.0;
    double cumulative_exposure = 0.0;
    double min_fire_margin = 1e9;

    for (std::size_t i = 0U; i < rev_nodes.size(); ++i) {
        const std::size_t ni = rev_nodes[i];
        out.route.waypoint_nodes.push_back(nodes[ni].node_id);
        out.route.waypoint_rooms.push_back(nodes[ni].room_id);

        sensors::RouteStep step{};
        step.node_id = nodes[ni].node_id;
        step.room_id = nodes[ni].room_id;
        if (i > 0U && parent_edge[ni] != nullptr) {
            step.edge_id = parent_edge[ni]->edge_id;
            step.distance_m = parent_edge[ni]->distance_m;
            step.exposure_risk = parent_cost[ni].exposure_risk;
            step.predicted_fire_arrival_s = parent_cost[ni].fire_margin_s;
            total_dist += parent_edge[ni]->distance_m;
            total_time += parent_cost[ni].travel_time_s;
            max_hazard = std::max(max_hazard, parent_cost[ni].exposure_risk);
            cumulative_exposure += parent_cost[ni].exposure_risk;
            min_fire_margin = std::min(min_fire_margin, parent_cost[ni].fire_margin_s);
        }
        out.route.steps.push_back(step);

        if (hazard_by_room.find(nodes[ni].room_id.value()) != hazard_by_room.end()) {
            out.supporting_hazards.push_back(nodes[ni].room_id.value());
        }
    }

    out.route.total_distance_m = total_dist;
    out.route.estimated_travel_time_s = total_time;
    out.route.max_segment_hazard = max_hazard;
    out.route.cumulative_exposure_risk = cumulative_exposure;
    out.route.min_fire_margin_s = min_fire_margin;
    if (max_hazard <= 0.25) {
        out.route.status = sensors::RouteEvaluationStatus::OptimalSafe;
    } else if (max_hazard <= 0.65) {
        out.route.status = sensors::RouteEvaluationStatus::SuboptimalHazardExposed;
    } else {
        out.route.status = sensors::RouteEvaluationStatus::DegradedPassable;
    }

    std::ostringstream rat;
    rat << to_string(request.algorithm)
        << ":" << to_string(request.route_kind)
        << ";waypoints=" << out.route.waypoint_nodes.size()
        << ";distance_m=" << total_dist
        << ";max_hazard=" << max_hazard;
    out.route.rationale = rat.str();

    return out;
}

} // namespace

SafeRoutePlanner::SafeRoutePlanner(std::unique_ptr<IRouteCostStrategy> strategy)
    : strategy_(strategy != nullptr ? std::move(strategy)
                                    : std::make_unique<RuleBasedRouteCostStrategy>()) {}

void SafeRoutePlanner::set_strategy(std::unique_ptr<IRouteCostStrategy> strategy) {
    if (strategy != nullptr) {
        strategy_ = std::move(strategy);
    }
}

const IRouteCostStrategy& SafeRoutePlanner::strategy() const noexcept {
    return *strategy_;
}

RouteResult SafeRoutePlanner::plan_route(
    const RouteRequest& request,
    const MissionInputSnapshot& input) const {
    return plan_route(request, input.graph_nodes, input.graph_edges, input.hazard_assessments);
}

RouteResult SafeRoutePlanner::plan_route(
    const RouteRequest& request,
    const std::vector<sensors::DecisionGraphNode>& nodes,
    const std::vector<sensors::DecisionGraphEdge>& edges,
    const std::vector<sensors::RoomHazardAssessment>& hazards) const {
    RouteResult res{};
    res.request_id = request.request_id;
    res.mission_id = request.mission_id;
    res.route_kind = request.route_kind;
    res.algorithm = request.algorithm;

    std::unordered_map<std::uint64_t, const sensors::RoomHazardAssessment*> hazard_by_room;
    hazard_by_room.reserve(hazards.size());
    for (const auto& h : hazards) {
        hazard_by_room[h.room_id.value()] = &h;
    }

    const SolverOutput primary = solve_graph(*strategy_, request, nodes, edges, hazard_by_room);
    res.found = primary.found;
    res.primary_route = primary.route;

    res.decision.decision_id = request.request_id;
    res.decision.decision_timestamp = request.timestamp;
    res.decision.decision_version = request.route_version;
    res.decision.decision_source = strategy_->strategy_name();
    res.decision.supporting_hazards = primary.supporting_hazards;

    if (!primary.found) {
        res.failure_reason = "No passable safe route found from source node";
        res.decision.confidence_score = 0.85;
        res.decision.evidence_list.push_back(
            "source_node=" + std::to_string(request.source_node_id) + ";status=NoRouteAvailable");
        res.decision.reason_codes.push_back(MissionReason{
            "NO_SAFE_ROUTE",
            res.failure_reason,
            "safe_route_planner"});
        return res;
    }

    res.decision.confidence_score = 0.94;
    res.decision.evidence_list.push_back(primary.route.rationale);
    res.decision.reason_codes.push_back(MissionReason{
        "SAFE_ROUTE_PLANNED",
        "Computed safe path using isolated route solver",
        "safe_route_planner"});

    if (request.require_backup && primary.route.waypoint_nodes.size() >= 3U) {
        RouteRequest backup_req = request;
        backup_req.route_kind = MissionRouteKind::BackupRoute;
        // Penalize intermediate nodes of the primary path to encourage a distinct backup path
        for (std::size_t i = 1U; i + 1U < primary.route.waypoint_nodes.size(); ++i) {
            backup_req.penalized_node_ids.push_back(primary.route.waypoint_nodes[i]);
        }
        const SolverOutput backup = solve_graph(*strategy_, backup_req, nodes, edges, hazard_by_room);
        if (backup.found && backup.route.waypoint_nodes != primary.route.waypoint_nodes) {
            res.backup_route = backup.route;
            res.decision.evidence_list.push_back("backup_route=" + backup.route.rationale);
        }
    }

    return res;
}

} // namespace firevision::mission::routing
