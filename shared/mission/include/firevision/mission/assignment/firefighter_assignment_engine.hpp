#ifndef FIREVISION_MISSION_ASSIGNMENT_FIREFIGHTER_ASSIGNMENT_ENGINE_HPP
#define FIREVISION_MISSION_ASSIGNMENT_FIREFIGHTER_ASSIGNMENT_ENGINE_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "firevision/geometry/geometry.hpp"
#include "firevision/mission/assignment/assignment_strategy.hpp"
#include "firevision/mission/domain/mission_domain_types.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::mission::assignment {

struct AssignmentRequest {
    MissionState mission{};
    geometry::Point3D target_position{};
    double estimated_route_cost_s{60.0};
};

struct AssignmentOutcome {
    MissionID mission_id{};
    bool assigned{false};
    MissionAssignment assignment{};
    MissionDecision decision{};
    std::string failure_reason{};
};

struct AssignmentBatchResult {
    std::vector<MissionAssignment> assignments{};
    std::vector<MissionDecision> decisions{};
    std::vector<AssignmentOutcome> outcomes{};
    std::size_t assigned_count{0U};
    std::size_t unassigned_count{0U};
    double average_workload_score{0.0};
    double min_scba_margin_s{0.0};
};

class FirefighterAssignmentEngine final {
public:
    explicit FirefighterAssignmentEngine(
        std::unique_ptr<IFirefighterAssignmentStrategy> strategy = nullptr);

    ~FirefighterAssignmentEngine() = default;
    FirefighterAssignmentEngine(const FirefighterAssignmentEngine&) = delete;
    FirefighterAssignmentEngine& operator=(const FirefighterAssignmentEngine&) = delete;
    FirefighterAssignmentEngine(FirefighterAssignmentEngine&&) noexcept = default;
    FirefighterAssignmentEngine& operator=(FirefighterAssignmentEngine&&) noexcept = default;

    void set_strategy(std::unique_ptr<IFirefighterAssignmentStrategy> strategy);
    [[nodiscard]] const IFirefighterAssignmentStrategy& strategy() const noexcept;

    [[nodiscard]] AssignmentOutcome assign_mission(
        const AssignmentRequest& request,
        const std::vector<ResponderProfile>& responders,
        const std::vector<sensors::RoomHazardAssessment>& hazards,
        time::Timestamp timestamp,
        std::uint64_t assignment_version,
        std::uint64_t assignment_id = 1U) const;

    [[nodiscard]] AssignmentBatchResult assign_batch(
        const std::vector<AssignmentRequest>& requests,
        const std::vector<ResponderProfile>& responders,
        const std::vector<sensors::RoomHazardAssessment>& hazards,
        time::Timestamp timestamp,
        std::uint64_t assignment_version) const;

private:
    std::unique_ptr<IFirefighterAssignmentStrategy> strategy_{};
};

} // namespace firevision::mission::assignment

#endif // FIREVISION_MISSION_ASSIGNMENT_FIREFIGHTER_ASSIGNMENT_ENGINE_HPP
