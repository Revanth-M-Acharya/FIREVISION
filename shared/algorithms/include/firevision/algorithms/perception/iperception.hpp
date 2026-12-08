#ifndef FIREVISION_ALGORITHMS_PERCEPTION_IPERCEPTION_HPP
#define FIREVISION_ALGORITHMS_PERCEPTION_IPERCEPTION_HPP

#include <vector>

#include "firevision/domain/entities.hpp"

namespace firevision::algorithms::perception {

class IPerceptionProcessor {
public:
    virtual ~IPerceptionProcessor() = default;
    [[nodiscard]] virtual std::vector<domain::Hazard> extract_hazards(
        const std::vector<domain::Sensor>& sensors) const = 0;
};

} // namespace firevision::algorithms::perception

#endif // FIREVISION_ALGORITHMS_PERCEPTION_IPERCEPTION_HPP
