#ifndef FIREVISION_MISSION_ROUTING_SAFE_ROUTE_PLANNER_HPP
#define FIREVISION_MISSION_ROUTING_SAFE_ROUTE_PLANNER_HPP

#include <memory>
#include <vector>

#include "firevision/mission/domain/mission_domain_types.hpp"
#include "firevision/mission/routing/route_strategy.hpp"
#include "firevision/mission/routing/route_types.hpp"
#include "firevision/sensors/ai_decision_types.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"

namespace firevision::mission::routing {

class SafeRoutePlanner final {
public:
    explicit SafeRoutePlanner(std::unique_ptr<IRouteCostStrategy> strategy = nullptr);

    ~SafeRoutePlanner() = default;
    SafeRoutePlanner(const SafeRoutePlanner&) = delete;
    SafeRoutePlanner& operator=(const SafeRoutePlanner&) = delete;
    SafeRoutePlanner(SafeRoutePlanner&&) noexcept = default;
    SafeRoutePlanner& operator=(SafeRoutePlanner&&) noexcept = default;

    void set_strategy(std::unique_ptr<IRouteCostStrategy> strategy);
    [[nodiscard]] const IRouteCostStrategy& strategy() const noexcept;

    [[nodiscard]] RouteResult plan_route(
        const RouteRequest& request,
        const MissionInputSnapshot& input) const;

    [[nodiscard]] RouteResult plan_route(
        const RouteRequest& request,
        const std::vector<sensors::DecisionGraphNode>& nodes,
        const std::vector<sensors::DecisionGraphEdge>& edges,
        const std::vector<sensors::RoomHazardAssessment>& hazards) const;

private:
    std::unique_ptr<IRouteCostStrategy> strategy_{};
};

} // namespace firevision::mission::routing

#endif // FIREVISION_MISSION_ROUTING_SAFE_ROUTE_PLANNER_HPP
