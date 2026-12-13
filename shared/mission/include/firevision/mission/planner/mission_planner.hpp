#ifndef FIREVISION_MISSION_PLANNER_MISSION_PLANNER_HPP
#define FIREVISION_MISSION_PLANNER_MISSION_PLANNER_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>

#include "firevision/mission/assignment/firefighter_assignment_engine.hpp"
#include "firevision/mission/domain/mission_codec.hpp"
#include "firevision/mission/domain/mission_domain_types.hpp"
#include "firevision/mission/routing/safe_route_planner.hpp"
#include "firevision/mission/victim/victim_prioritization_engine.hpp"

namespace firevision::mission::planner {

struct MissionPlannerConfig {
    std::size_t max_missions_per_plan{500U};
    double suppression_hazard_threshold{0.65};
    double containment_hazard_threshold{0.45};
    double isolation_hazard_threshold{0.50};
    double monitor_hazard_threshold{0.15};
    double medical_followup_threshold{0.55};
    double low_confidence_recon_threshold{0.70};
    routing::RouteAlgorithm default_route_algorithm{routing::RouteAlgorithm::AStar};
    bool enable_backup_routes{true};
};

struct MissionPlanOutput {
    std::shared_ptr<const MissionSnapshot> snapshot{};
    MissionValidationReport validation_report{};
    MissionPlannerState planner_state{};
};

class MissionPlanner final {
public:
    explicit MissionPlanner(MissionPlannerConfig config = {});

    ~MissionPlanner() = default;
    MissionPlanner(const MissionPlanner&) = delete;
    MissionPlanner& operator=(const MissionPlanner&) = delete;
    MissionPlanner(MissionPlanner&&) = delete;
    MissionPlanner& operator=(MissionPlanner&&) = delete;

    [[nodiscard]] const MissionPlannerConfig& config() const noexcept { return config_; }

    [[nodiscard]] victim::VictimPrioritizationEngine& victim_engine() noexcept {
        return victim_engine_;
    }
    [[nodiscard]] routing::SafeRoutePlanner& route_planner() noexcept {
        return route_planner_;
    }
    [[nodiscard]] assignment::FirefighterAssignmentEngine& assignment_engine() noexcept {
        return assignment_engine_;
    }

    [[nodiscard]] MissionPlanOutput plan(const MissionInputSnapshot& input);

    [[nodiscard]] std::shared_ptr<const MissionSnapshot> latest_snapshot() const;
    [[nodiscard]] MissionPlannerState planner_state() const;

private:
    MissionPlannerConfig config_{};
    victim::VictimPrioritizationEngine victim_engine_{};
    routing::SafeRoutePlanner route_planner_{};
    assignment::FirefighterAssignmentEngine assignment_engine_{};

    mutable std::mutex mutex_{};
    MissionPlannerState state_{};
    std::shared_ptr<const MissionSnapshot> latest_snapshot_{};
};

} // namespace firevision::mission::planner

#endif // FIREVISION_MISSION_PLANNER_MISSION_PLANNER_HPP
