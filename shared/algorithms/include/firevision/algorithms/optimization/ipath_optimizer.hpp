#ifndef FIREVISION_ALGORITHMS_OPTIMIZATION_IPATH_OPTIMIZER_HPP
#define FIREVISION_ALGORITHMS_OPTIMIZATION_IPATH_OPTIMIZER_HPP

#include <vector>

#include "firevision/domain/building_state.hpp"
#include "firevision/graph/graph.hpp"

namespace firevision::algorithms::optimization {

class IPathOptimizer {
public:
    virtual ~IPathOptimizer() = default;
    [[nodiscard]] virtual std::vector<graph::NodeId> optimize_path(
        const domain::BuildingState& state,
        const std::vector<graph::NodeId>& candidate_path) const = 0;
};

} // namespace firevision::algorithms::optimization

#endif // FIREVISION_ALGORITHMS_OPTIMIZATION_IPATH_OPTIMIZER_HPP
