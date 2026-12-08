#ifndef FIREVISION_DOMAIN_ENTITIES_HPP
#define FIREVISION_DOMAIN_ENTITIES_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "firevision/domain/ids/ids.hpp"

namespace firevision::domain {

/**
 * @brief 3D spatial coordinate in building-local meters.
 */
struct Coordinate3D {
    double x_m{0.0};
    double y_m{0.0};
    double z_m{0.0};
};

/**
 * @brief Confidence / certainty score in [0.0, 1.0].
 */
struct Confidence {
    double value{0.0};
};

/**
 * @brief Canonical representation of a physical building.
 */
struct Building {
    ids::BuildingId id{};
    std::string name{};
    std::uint32_t floor_count{0U};
};

/**
 * @brief Canonical representation of a building floor.
 */
struct Floor {
    ids::FloorId id{};
    ids::BuildingId building_id{};
    std::int32_t level_index{0};
    double elevation_m{0.0};
};

/**
 * @brief Canonical representation of an enclosed room on a floor.
 */
struct Room {
    ids::RoomId id{};
    ids::FloorId floor_id{};
    ids::ZoneId zone_id{};
    std::string label{};
    double area_sq_m{0.0};
};

/**
 * @brief Canonical representation of an operational safety/compartment zone.
 */
struct Zone {
    ids::ZoneId id{};
    ids::FloorId floor_id{};
    std::string name{};
};

/**
 * @brief Canonical representation of a building or responder sensor.
 */
struct Sensor {
    ids::SensorId id{};
    ids::ZoneId zone_id{};
    Coordinate3D position{};
    std::string kind{};
    bool online{false};
};

/**
 * @brief Canonical representation of a detected or reported fire source.
 */
struct FireSource {
    ids::HazardId hazard_id{};
    ids::ZoneId zone_id{};
    Coordinate3D origin{};
    double intensity{0.0};
    Confidence confidence{};
};

/**
 * @brief Canonical representation of a smoke-affected region.
 */
struct SmokeRegion {
    ids::HazardId hazard_id{};
    ids::ZoneId zone_id{};
    double density{0.0};
    double visibility_m{0.0};
    Confidence confidence{};
};

/**
 * @brief Canonical representation of an assessed physical or environmental hazard.
 */
struct Hazard {
    ids::HazardId id{};
    ids::ZoneId zone_id{};
    std::string category{};
    double severity{0.0};
    Confidence confidence{};
};

/**
 * @brief Canonical representation of a building egress exit.
 */
struct Exit {
    ids::ExitId id{};
    ids::FloorId floor_id{};
    Coordinate3D position{};
    bool passable{false};
};

/**
 * @brief Canonical representation of a vertical staircase shaft.
 */
struct Staircase {
    ids::StairId id{};
    ids::BuildingId building_id{};
    std::vector<ids::FloorId> connected_floors{};
    bool passable{false};
};

/**
 * @brief Canonical representation of an elevator shaft/car.
 */
struct Elevator {
    ids::ElevatorId id{};
    ids::BuildingId building_id{};
    std::vector<ids::FloorId> served_floors{};
    bool operational{false};
};

/**
 * @brief Canonical representation of a civilian occupant or group anchor.
 */
struct Occupant {
    ids::OccupantId id{};
    ids::ZoneId zone_id{};
    Coordinate3D position{};
    std::uint32_t count{1U};
    Confidence confidence{};
};

/**
 * @brief Canonical representation of a firefighter / rescue responder.
 */
struct Firefighter {
    ids::FirefighterId id{};
    ids::ZoneId current_zone_id{};
    Coordinate3D position{};
    std::string callsign{};
    bool available{false};
};

/**
 * @brief Canonical representation of an authorized incident commander.
 */
struct Commander {
    ids::CommanderId id{};
    std::string callsign{};
    std::string role{};
};

/**
 * @brief Phase 1.5 placeholder for future Mission Orchestration entities (no logic).
 */
struct MissionPlaceholder {
    ids::MissionId id{};
    ids::IncidentId incident_id{};
    ids::CommanderId assigned_commander_id{};
    std::uint32_t priority{0U};
};

} // namespace firevision::domain

#endif // FIREVISION_DOMAIN_ENTITIES_HPP
