#ifndef FIREVISION_MISSION_ASSIGNMENT_ASSIGNMENT_STRATEGY_HPP
#define FIREVISION_MISSION_ASSIGNMENT_ASSIGNMENT_STRATEGY_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "firevision/geometry/geometry.hpp"
#include "firevision/mission/domain/mission_domain_types.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"

namespace firevision::mission::assignment {

struct AssignmentScoringWeights {
    std::uint32_t max_active_missions_per_responder{2U};
    double min_scba_bar{80.0};
    double max_heart_rate_bpm{175.0};
    double max_core_temp_c{39.2};
    double scba_weight{0.35};
    double distance_weight{0.25};
    double workload_weight{0.20};
    double biometric_weight{0.10};
    double equipment_weight{0.10};
};

struct AssignmentCandidateScore {
    domain::ids::FirefighterId responder_id{};
    bool eligible{false};
    double suitability_score{0.0};
    double estimated_scba_margin_s{0.0};
    double workload_score{0.0};
    double distance_m{0.0};
    double confidence_score{1.0};
    std::string rejection_reason{};
    std::vector<MissionReason> reasons{};
    std::vector<std::string> evidence{};
};

class IFirefighterAssignmentStrategy {
public:
    virtual ~IFirefighterAssignmentStrategy() = default;

    [[nodiscard]] virtual std::string strategy_name() const = 0;

    [[nodiscard]] virtual AssignmentCandidateScore evaluate_candidate(
        const ResponderProfile& responder,
        const MissionState& mission,
        const geometry::Point3D& target_position,
        double estimated_route_cost_s,
        const std::vector<sensors::RoomHazardAssessment>& hazards) const = 0;
};

class RuleBasedAssignmentStrategy final : public IFirefighterAssignmentStrategy {
public:
    explicit RuleBasedAssignmentStrategy(AssignmentScoringWeights weights = {}) noexcept
        : weights_(weights) {}

    [[nodiscard]] std::string strategy_name() const override;

    [[nodiscard]] AssignmentCandidateScore evaluate_candidate(
        const ResponderProfile& responder,
        const MissionState& mission,
        const geometry::Point3D& target_position,
        double estimated_route_cost_s,
        const std::vector<sensors::RoomHazardAssessment>& hazards) const override;

    [[nodiscard]] const AssignmentScoringWeights& weights() const noexcept { return weights_; }

private:
    AssignmentScoringWeights weights_{};
};

} // namespace firevision::mission::assignment

#endif // FIREVISION_MISSION_ASSIGNMENT_ASSIGNMENT_STRATEGY_HPP
