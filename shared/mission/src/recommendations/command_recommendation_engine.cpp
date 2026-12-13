#include "firevision/mission/recommendations/command_recommendation_engine.hpp"

#include <algorithm>

namespace firevision::mission::recommendations {

CommandRecommendationEngine::CommandRecommendationEngine(
    std::unique_ptr<IRecommendationStrategy> strategy)
    : strategy_(strategy != nullptr ? std::move(strategy)
                                    : std::make_unique<RuleBasedRecommendationStrategy>()) {}

void CommandRecommendationEngine::set_strategy(
    std::unique_ptr<IRecommendationStrategy> strategy) {
    if (strategy != nullptr) {
        strategy_ = std::move(strategy);
    }
}

const IRecommendationStrategy& CommandRecommendationEngine::strategy() const noexcept {
    return *strategy_;
}

RecommendationReport CommandRecommendationEngine::recommend(
    const MissionInputSnapshot& input,
    const MissionSnapshot& mission_snapshot) const {
    RecommendationReport report{};
    const RecommendationContext ctx{input, mission_snapshot};
    report.recommendations = strategy_->generate(ctx);

    // Deterministic ranking: priority descending, confidence descending, kind ascending, id ascending
    std::sort(
        report.recommendations.begin(),
        report.recommendations.end(),
        [](const MissionRecommendation& a, const MissionRecommendation& b) {
            if (static_cast<int>(a.priority) != static_cast<int>(b.priority)) {
                return static_cast<int>(a.priority) > static_cast<int>(b.priority);
            }
            if (a.confidence != b.confidence) {
                return a.confidence > b.confidence;
            }
            if (static_cast<int>(a.kind) != static_cast<int>(b.kind)) {
                return static_cast<int>(a.kind) < static_cast<int>(b.kind);
            }
            return a.recommendation_id < b.recommendation_id;
        });

    report.validation_report.valid = true;
    report.decisions.reserve(report.recommendations.size());

    double sum_conf = 0.0;
    std::uint64_t next_decision_id = 1U;
    for (auto& rec : report.recommendations) {
        // Hard safety invariant: recommendations are strictly advisory only
        rec.command.advisory_only = true;
        const MissionValidationReport vr = MissionValidator::validate_recommendation(rec);
        if (!vr.valid) {
            report.validation_report.valid = false;
            report.validation_report.errors.insert(
                report.validation_report.errors.end(),
                vr.errors.begin(),
                vr.errors.end());
        }

        MissionDecision d{};
        d.decision_id = next_decision_id++;
        d.confidence_score = rec.confidence;
        d.evidence_list = rec.evidence_list;
        d.supporting_sensors = rec.supporting_sensors;
        d.supporting_hazards = rec.supporting_hazards;
        d.reason_codes = rec.reason_codes;
        d.decision_timestamp = rec.issued_at;
        d.decision_version = rec.recommendation_version;
        d.decision_source = strategy_->strategy_name();
        report.decisions.push_back(std::move(d));

        sum_conf += rec.confidence;
    }

    if (!report.recommendations.empty()) {
        report.average_confidence =
            sum_conf / static_cast<double>(report.recommendations.size());
    }

    return report;
}

std::vector<MissionRecommendation> CommandRecommendationEngine::top_k(
    const RecommendationReport& report,
    std::size_t k) const {
    const std::size_t count = std::min(k, report.recommendations.size());
    return std::vector<MissionRecommendation>(
        report.recommendations.begin(),
        report.recommendations.begin() + static_cast<std::ptrdiff_t>(count));
}

} // namespace firevision::mission::recommendations
