#ifndef FIREVISION_MISSION_RECOMMENDATIONS_COMMAND_RECOMMENDATION_ENGINE_HPP
#define FIREVISION_MISSION_RECOMMENDATIONS_COMMAND_RECOMMENDATION_ENGINE_HPP

#include <cstddef>
#include <memory>
#include <vector>

#include "firevision/mission/domain/mission_codec.hpp"
#include "firevision/mission/domain/mission_domain_types.hpp"
#include "firevision/mission/recommendations/recommendation_strategy.hpp"

namespace firevision::mission::recommendations {

struct RecommendationReport {
    std::vector<MissionRecommendation> recommendations{};
    std::vector<MissionDecision> decisions{};
    MissionValidationReport validation_report{};
    double average_confidence{1.0};
};

class CommandRecommendationEngine final {
public:
    explicit CommandRecommendationEngine(
        std::unique_ptr<IRecommendationStrategy> strategy = nullptr);

    ~CommandRecommendationEngine() = default;
    CommandRecommendationEngine(const CommandRecommendationEngine&) = delete;
    CommandRecommendationEngine& operator=(const CommandRecommendationEngine&) = delete;
    CommandRecommendationEngine(CommandRecommendationEngine&&) noexcept = default;
    CommandRecommendationEngine& operator=(CommandRecommendationEngine&&) noexcept = default;

    void set_strategy(std::unique_ptr<IRecommendationStrategy> strategy);
    [[nodiscard]] const IRecommendationStrategy& strategy() const noexcept;

    // Pure advisory evaluation: never mutates missions, responders, or building state.
    [[nodiscard]] RecommendationReport recommend(
        const MissionInputSnapshot& input,
        const MissionSnapshot& mission_snapshot) const;

    [[nodiscard]] std::vector<MissionRecommendation> top_k(
        const RecommendationReport& report,
        std::size_t k) const;

private:
    std::unique_ptr<IRecommendationStrategy> strategy_{};
};

} // namespace firevision::mission::recommendations

#endif // FIREVISION_MISSION_RECOMMENDATIONS_COMMAND_RECOMMENDATION_ENGINE_HPP
