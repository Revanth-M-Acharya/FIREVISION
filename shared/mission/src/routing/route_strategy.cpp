#include "firevision/mission/routing/route_strategy.hpp"

#include <algorithm>
#include <cmath>

namespace firevision::mission::routing {
namespace {

[[nodiscard]] double clamp01(double v) noexcept {
    if (!std::isfinite(v)) {
        return 0.0;
    }
    return std::clamp(v, 0.0, 1.0);
}

[[nodiscard]] double non_negative(double v) noexcept {
    if (!std::isfinite(v) || v < 0.0) {
        return 0.0;
    }
    return v;
}

} // namespace

std::string RuleBasedRouteCostStrategy::strategy_name() const {
    return "RuleBasedRouteCostStrategy";
}

RouteEdgeCostResult RuleBasedRouteCostStrategy::evaluate_edge(
    const sensors::DecisionGraphEdge& edge,
    const sensors::DecisionGraphNode& /*from_node*/,
    const sensors::DecisionGraphNode& to_node,
    const RouteEdgeHazardContext& hazard_context,
    const RouteRequest& request,
    double elapsed_s) const {
    RouteEdgeCostResult res{};

    if (edge.manual_blocked || hazard_context.blocked) {
        return res;
    }
    for (const auto blocked_eid : request.blocked_edge_ids) {
        if (edge.edge_id == blocked_eid) {
            return res;
        }
    }
    for (const auto blocked_rid : request.blocked_room_ids) {
        if (to_node.room_id == blocked_rid) {
            return res;
        }
    }

    const double collapse = clamp01(hazard_context.collapse_risk);
    if (collapse >= weights_.max_passable_collapse_risk) {
        return res;
    }

    const bool firefighter_capable =
        (request.route_kind == MissionRouteKind::FirefighterRoute ||
         request.route_kind == MissionRouteKind::EmergencyRoute);
    if (!hazard_context.tenable && !firefighter_capable) {
        return res;
    }

    const double dist = std::max(0.5, non_negative(edge.distance_m));
    const double base_speed = std::max(0.25, non_negative(request.travel_speed_mps));
    const double smoke = clamp01(hazard_context.smoke_score);
    const double heat = clamp01(hazard_context.heat_score);
    const double co = clamp01(hazard_context.co_score);
    const double exposure = clamp01(std::max({hazard_context.hazard_score, smoke, heat, co}));

    if (exposure > request.max_exposure_risk && !firefighter_capable) {
        return res;
    }

    const double effective_speed = std::max(0.20, base_speed * (1.0 - 0.55 * smoke));
    const double travel_s = dist / effective_speed;
    const double arrival_s = non_negative(elapsed_s) + travel_s;
    const double fire_margin_s = hazard_context.fire_arrival_time_s - arrival_s;

    if (fire_margin_s < weights_.min_fire_arrival_margin_s && !firefighter_capable) {
        return res;
    }

    double fire_spread_risk = 0.0;
    if (fire_margin_s < 120.0) {
        fire_spread_risk = clamp01((120.0 - std::max(0.0, fire_margin_s)) / 120.0);
    }

    double cost = (dist * weights_.distance_weight) +
                  (smoke * weights_.smoke_penalty) +
                  (heat * weights_.heat_penalty) +
                  (co * weights_.co_penalty) +
                  (collapse * weights_.collapse_penalty) +
                  (fire_spread_risk * weights_.fire_spread_penalty);

    // Penalize intermediate nodes belonging to primary route when computing BackupRoute
    for (const auto pid : request.penalized_node_ids) {
        if (to_node.node_id == pid) {
            cost *= weights_.alternate_node_penalty_multiplier;
            break;
        }
    }

    res.passable = true;
    res.cost = std::max(0.1, cost);
    res.travel_time_s = travel_s;
    res.exposure_risk = exposure;
    res.fire_margin_s = fire_margin_s;
    return res;
}

double RuleBasedRouteCostStrategy::heuristic(
    const sensors::DecisionGraphNode& from_node,
    const sensors::DecisionGraphNode& to_node) const noexcept {
    const double dx = from_node.position.x - to_node.position.x;
    const double dy = from_node.position.y - to_node.position.y;
    const double dz = from_node.position.z - to_node.position.z;
    const double d = std::sqrt(dx * dx + dy * dy + dz * dz);
    return std::isfinite(d) ? d * weights_.distance_weight : 0.0;
}

} // namespace firevision::mission::routing
