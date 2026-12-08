#ifndef FIREVISION_ALGORITHMS_ROUTING_IROUTE_PLANNER_HPP
#define FIREVISION_ALGORITHMS_ROUTING_IROUTE_PLANNER_HPP

#include <vector>

#include "firevision/domain/building_state.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/graph/graph.hpp"

namespace firevision::algorithms::routing {

/**
 * @brief Abstract deterministic route-planning interface (interface only).
 */
class IRoutePlanner {
public:
    virtual ~IRoutePlanner() = default;
    [[nodiscard]] virtual std::vector<graph::NodeId> plan_route(
        const domain::BuildingState& state,
        const geometry::Point3D& start,
        const geometry::Point3D& goal) const = 0;
};

} // namespace firevision::algorithms::routing

#endif // FIREVISION_ALGORITHMS_ROUTING_IROUTE_PLANNER_HPP
