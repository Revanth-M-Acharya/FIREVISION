#ifndef FIREVISION_MISSION_ROUTING_ROUTE_STRATEGY_HPP
#define FIREVISION_MISSION_ROUTING_ROUTE_STRATEGY_HPP

#include <string>

#include "firevision/mission/routing/route_types.hpp"
#include "firevision/sensors/ai_decision_types.hpp"

namespace firevision::mission::routing {

struct RouteCostWeights {
    double distance_weight{1.0};
    double smoke_penalty{18.0};
    double heat_penalty{25.0};
    double co_penalty{20.0};
    double collapse_penalty{40.0};
    double fire_spread_penalty{30.0};
    double alternate_node_penalty_multiplier{3.5};
    double max_passable_collapse_risk{0.85};
    double min_fire_arrival_margin_s{5.0};
};

class IRouteCostStrategy {
public:
    virtual ~IRouteCostStrategy() = default;

    [[nodiscard]] virtual std::string strategy_name() const = 0;

    [[nodiscard]] virtual RouteEdgeCostResult evaluate_edge(
        const sensors::DecisionGraphEdge& edge,
        const sensors::DecisionGraphNode& from_node,
        const sensors::DecisionGraphNode& to_node,
        const RouteEdgeHazardContext& hazard_context,
        const RouteRequest& request,
        double elapsed_s) const = 0;

    [[nodiscard]] virtual double heuristic(
        const sensors::DecisionGraphNode& from_node,
        const sensors::DecisionGraphNode& to_node) const noexcept = 0;
};

class RuleBasedRouteCostStrategy final : public IRouteCostStrategy {
public:
    explicit RuleBasedRouteCostStrategy(RouteCostWeights weights = {}) noexcept
        : weights_(weights) {}

    [[nodiscard]] std::string strategy_name() const override;

    [[nodiscard]] RouteEdgeCostResult evaluate_edge(
        const sensors::DecisionGraphEdge& edge,
        const sensors::DecisionGraphNode& from_node,
        const sensors::DecisionGraphNode& to_node,
        const RouteEdgeHazardContext& hazard_context,
        const RouteRequest& request,
        double elapsed_s) const override;

    [[nodiscard]] double heuristic(
        const sensors::DecisionGraphNode& from_node,
        const sensors::DecisionGraphNode& to_node) const noexcept override;

    [[nodiscard]] const RouteCostWeights& weights() const noexcept { return weights_; }

private:
    RouteCostWeights weights_{};
};

} // namespace firevision::mission::routing

#endif // FIREVISION_MISSION_ROUTING_ROUTE_STRATEGY_HPP
