#ifndef FIREVISION_MISSION_VICTIM_VICTIM_STRATEGY_HPP
#define FIREVISION_MISSION_VICTIM_VICTIM_STRATEGY_HPP

#include <string>
#include <vector>

#include "firevision/mission/domain/mission_domain_types.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"

namespace firevision::mission::victim {

struct VictimScoringWeights {
    double heat_weight{0.22};
    double smoke_weight{0.20};
    double co_weight{0.20};
    double collapse_weight{0.18};
    double medical_weight{0.15};
    double distance_weight{0.05};
    double trapped_bonus_score{15.0};
    double collapsed_bonus_score{15.0};
    double inaccessible_bonus_score{10.0};
    double missing_base_score{55.0};
    double critical_threshold{75.0};
    double high_threshold{50.0};
    double medium_threshold{25.0};
};

struct VictimScoringOutput {
    VictimPriorityBucket bucket{VictimPriorityBucket::Low};
    double priority_score{0.0};
    double survivability{1.0};
    double estimated_rescue_time_s{0.0};
    double danger_index{0.0};
    double confidence_score{1.0};
    std::vector<MissionReason> reasons{};
    std::vector<std::string> evidence{};
};

class IVictimScoringStrategy {
public:
    virtual ~IVictimScoringStrategy() = default;

    [[nodiscard]] virtual std::string strategy_name() const = 0;

    [[nodiscard]] virtual VictimScoringOutput score(
        const VictimProfile& victim,
        const sensors::RoomHazardAssessment* room_hazard) const = 0;
};

class RuleBasedVictimScoringStrategy final : public IVictimScoringStrategy {
public:
    explicit RuleBasedVictimScoringStrategy(VictimScoringWeights weights = {}) noexcept
        : weights_(weights) {}

    [[nodiscard]] std::string strategy_name() const override;

    [[nodiscard]] VictimScoringOutput score(
        const VictimProfile& victim,
        const sensors::RoomHazardAssessment* room_hazard) const override;

    [[nodiscard]] const VictimScoringWeights& weights() const noexcept { return weights_; }

private:
    VictimScoringWeights weights_{};
};

} // namespace firevision::mission::victim

#endif // FIREVISION_MISSION_VICTIM_VICTIM_STRATEGY_HPP
