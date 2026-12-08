#ifndef FIREVISION_DOMAIN_BUILDING_STATE_HPP
#define FIREVISION_DOMAIN_BUILDING_STATE_HPP

#include <cstdint>
#include <vector>

#include "firevision/domain/entities.hpp"

namespace firevision::domain {

/**
 * @brief Canonical immutable snapshot of the Building State Model (data representation only).
 * @note Contains no fire, smoke, routing, or mission orchestration logic.
 */
struct BuildingState {
    ids::IncidentId incident_id{};
    std::uint64_t version{0U};
    Building building{};
    std::vector<Floor> floors{};
    std::vector<Room> rooms{};
    std::vector<Zone> zones{};
    std::vector<Sensor> sensors{};
    std::vector<FireSource> fire_sources{};
    std::vector<SmokeRegion> smoke_regions{};
    std::vector<Hazard> hazards{};
    std::vector<Exit> exits{};
    std::vector<Staircase> staircases{};
    std::vector<Elevator> elevators{};
    std::vector<Occupant> occupants{};
    std::vector<Firefighter> firefighters{};
    std::vector<Commander> commanders{};
    std::vector<MissionPlaceholder> missions{};
};

} // namespace firevision::domain

#endif // FIREVISION_DOMAIN_BUILDING_STATE_HPP
