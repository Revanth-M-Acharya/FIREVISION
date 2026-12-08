#ifndef FIREVISION_ALGORITHMS_LOCALIZATION_ILOCALIZER_HPP
#define FIREVISION_ALGORITHMS_LOCALIZATION_ILOCALIZER_HPP

#include "firevision/domain/ids/ids.hpp"
#include "firevision/geometry/geometry.hpp"

namespace firevision::algorithms::localization {

class ILocalizer {
public:
    virtual ~ILocalizer() = default;
    [[nodiscard]] virtual geometry::BuildingCoordinate estimate_position(
        domain::ids::FirefighterId responder_id) const = 0;
};

class IPoseEstimator {
public:
    virtual ~IPoseEstimator() = default;
    [[nodiscard]] virtual geometry::Transform3D estimate_pose(
        domain::ids::SensorId sensor_id) const = 0;
};

} // namespace firevision::algorithms::localization

#endif // FIREVISION_ALGORITHMS_LOCALIZATION_ILOCALIZER_HPP
