#ifndef FIREVISION_ALGORITHMS_PREDICTION_IPREDICTORS_HPP
#define FIREVISION_ALGORITHMS_PREDICTION_IPREDICTORS_HPP

#include <vector>

#include "firevision/domain/building_state.hpp"
#include "firevision/units/units.hpp"

namespace firevision::algorithms::prediction {

class ISmokePredictor {
public:
    virtual ~ISmokePredictor() = default;
    [[nodiscard]] virtual std::vector<domain::SmokeRegion> predict_smoke(
        const domain::BuildingState& state, units::Time horizon) const = 0;
};

class IRiskPredictor {
public:
    virtual ~IRiskPredictor() = default;
    [[nodiscard]] virtual std::vector<domain::Hazard> predict_risk(
        const domain::BuildingState& state, units::Time horizon) const = 0;
};

class IOccupancyPredictor {
public:
    virtual ~IOccupancyPredictor() = default;
    [[nodiscard]] virtual std::vector<domain::Occupant> predict_occupancy(
        const domain::BuildingState& state, units::Time horizon) const = 0;
};

} // namespace firevision::algorithms::prediction

#endif // FIREVISION_ALGORITHMS_PREDICTION_IPREDICTORS_HPP
