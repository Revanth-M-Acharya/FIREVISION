#ifndef FIREVISION_MISSION_ROUTING_ROUTE_TYPES_HPP
#define FIREVISION_MISSION_ROUTING_ROUTE_TYPES_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "firevision/domain/ids/ids.hpp"
#include "firevision/mission/domain/mission_domain_types.hpp"
#include "firevision/sensors/ai_decision_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::mission::routing {

enum class MissionRouteKind : std::uint8_t {
    PrimaryRoute = 0U,
    BackupRoute = 1U,
    EmergencyRoute = 2U,
    EvacuationRoute = 3U,
    FirefighterRoute = 4U,
    VictimRoute = 5U
};

[[nodiscard]] constexpr const char* to_string(MissionRouteKind kind) noexcept {
    switch (kind) {
        case MissionRouteKind::PrimaryRoute: return "PrimaryRoute";
        case MissionRouteKind::BackupRoute: return "BackupRoute";
        case MissionRouteKind::EmergencyRoute: return "EmergencyRoute";
        case MissionRouteKind::EvacuationRoute: return "EvacuationRoute";
        case MissionRouteKind::FirefighterRoute: return "FirefighterRoute";
        case MissionRouteKind::VictimRoute: return "VictimRoute";
    }
    return "PrimaryRoute";
}

enum class RouteAlgorithm : std::uint8_t {
    AStar = 0U,
    Dijkstra = 1U
};

[[nodiscard]] constexpr const char* to_string(RouteAlgorithm alg) noexcept {
    switch (alg) {
        case RouteAlgorithm::AStar: return "AStar";
        case RouteAlgorithm::Dijkstra: return "Dijkstra";
    }
    return "AStar";
}

struct RouteEdgeHazardContext {
    double smoke_score{0.0};
    double heat_score{0.0};
    double co_score{0.0};
    double collapse_risk{0.0};
    double hazard_score{0.0};
    double fire_arrival_time_s{1e9};
    bool tenable{true};
    bool blocked{false};
};

struct RouteEdgeCostResult {
    bool passable{false};
    double cost{0.0};
    double travel_time_s{0.0};
    double exposure_risk{0.0};
    double fire_margin_s{1e9};
};

struct RouteRequest {
    std::uint64_t request_id{0U};
    MissionID mission_id{};
    std::uint64_t source_node_id{0U};
    std::uint64_t target_node_id{0U};
    MissionRouteKind route_kind{MissionRouteKind::PrimaryRoute};
    RouteAlgorithm algorithm{RouteAlgorithm::AStar};
    bool allow_any_exit{false};
    bool require_backup{false};
    double max_exposure_risk{0.85};
    double travel_speed_mps{1.25};
    std::vector<domain::ids::RoomId> blocked_room_ids{};
    std::vector<std::uint64_t> blocked_edge_ids{};
    std::vector<std::uint64_t> penalized_node_ids{};
    time::Timestamp timestamp{};
    std::uint64_t route_version{1U};
};

struct RouteResult {
    std::uint64_t request_id{0U};
    MissionID mission_id{};
    MissionRouteKind route_kind{MissionRouteKind::PrimaryRoute};
    RouteAlgorithm algorithm{RouteAlgorithm::AStar};
    bool found{false};
    sensors::RouteRecommendation primary_route{};
    std::optional<sensors::RouteRecommendation> backup_route{};
    MissionDecision decision{};
    std::string failure_reason{};
};

} // namespace firevision::mission::routing

#endif // FIREVISION_MISSION_ROUTING_ROUTE_TYPES_HPP
