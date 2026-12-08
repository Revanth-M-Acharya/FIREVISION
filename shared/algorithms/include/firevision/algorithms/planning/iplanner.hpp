#ifndef FIREVISION_ALGORITHMS_PLANNING_IPLANNER_HPP
#define FIREVISION_ALGORITHMS_PLANNING_IPLANNER_HPP

#include <vector>

#include "firevision/domain/building_state.hpp"

namespace firevision::algorithms::planning {

class IPlanner {
public:
    virtual ~IPlanner() = default;
    [[nodiscard]] virtual std::vector<domain::MissionPlaceholder> propose_missions(
        const domain::BuildingState& state) const = 0;
};

} // namespace firevision::algorithms::planning

#endif // FIREVISION_ALGORITHMS_PLANNING_IPLANNER_HPP
