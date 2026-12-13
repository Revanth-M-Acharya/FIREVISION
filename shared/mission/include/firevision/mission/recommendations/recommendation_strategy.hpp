#ifndef FIREVISION_MISSION_RECOMMENDATIONS_RECOMMENDATION_STRATEGY_HPP
#define FIREVISION_MISSION_RECOMMENDATIONS_RECOMMENDATION_STRATEGY_HPP

#include <string>
#include <vector>

#include "firevision/mission/domain/mission_domain_types.hpp"

namespace firevision::mission::recommendations {

struct RecommendationContext {
    const MissionInputSnapshot& input;
    const MissionSnapshot& mission_snapshot;
};

class IRecommendationStrategy {
public:
    virtual ~IRecommendationStrategy() = default;

    [[nodiscard]] virtual std::string strategy_name() const = 0;

    [[nodiscard]] virtual std::vector<MissionRecommendation> generate(
        const RecommendationContext& context) const = 0;
};

class RuleBasedRecommendationStrategy final : public IRecommendationStrategy {
public:
    RuleBasedRecommendationStrategy() = default;

    [[nodiscard]] std::string strategy_name() const override;

    [[nodiscard]] std::vector<MissionRecommendation> generate(
        const RecommendationContext& context) const override;
};

} // namespace firevision::mission::recommendations

#endif // FIREVISION_MISSION_RECOMMENDATIONS_RECOMMENDATION_STRATEGY_HPP
