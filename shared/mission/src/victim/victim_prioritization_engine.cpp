#include "firevision/mission/victim/victim_prioritization_engine.hpp"

#include <algorithm>
#include <unordered_map>

namespace firevision::mission::victim {

VictimPrioritizationEngine::VictimPrioritizationEngine(
    std::unique_ptr<IVictimScoringStrategy> strategy)
    : strategy_(strategy != nullptr ? std::move(strategy)
                                    : std::make_unique<RuleBasedVictimScoringStrategy>()) {}

void VictimPrioritizationEngine::set_strategy(std::unique_ptr<IVictimScoringStrategy> strategy) {
    if (strategy != nullptr) {
        strategy_ = std::move(strategy);
    }
}

const IVictimScoringStrategy& VictimPrioritizationEngine::strategy() const noexcept {
    return *strategy_;
}

int VictimPrioritizationEngine::bucket_urgency_rank(VictimPriorityBucket bucket) noexcept {
    switch (bucket) {
        case VictimPriorityBucket::Critical: return 0;
        case VictimPriorityBucket::Trapped: return 1;
        case VictimPriorityBucket::Missing: return 2;
        case VictimPriorityBucket::High: return 3;
        case VictimPriorityBucket::Medium: return 4;
        case VictimPriorityBucket::Low: return 5;
        case VictimPriorityBucket::AlreadySafe: return 6;
        case VictimPriorityBucket::AlreadyRescued: return 7;
    }
    return 7;
}

VictimPrioritizationResult VictimPrioritizationEngine::prioritize(
    const MissionInputSnapshot& input) const {
    return prioritize(input.victims, input.hazard_assessments, input.timestamp, input.bsm_version);
}

VictimPrioritizationResult VictimPrioritizationEngine::prioritize(
    const std::vector<VictimProfile>& victims,
    const std::vector<sensors::RoomHazardAssessment>& hazards,
    time::Timestamp timestamp,
    std::uint64_t version) const {
    VictimPrioritizationResult result{};

    std::unordered_map<std::uint64_t, const sensors::RoomHazardAssessment*> hazard_by_room;
    hazard_by_room.reserve(hazards.size());
    for (const auto& h : hazards) {
        hazard_by_room[h.room_id.value()] = &h;
    }

    result.prioritized_victims.reserve(victims.size());
    result.decisions.reserve(victims.size());

    double sum_survivability = 0.0;
    double sum_confidence = 0.0;
    double max_danger = 0.0;
    std::uint64_t next_decision_id = 1U;

    for (const auto& v : victims) {
        const auto it = hazard_by_room.find(v.room_id.value());
        const sensors::RoomHazardAssessment* room_hazard =
            (it != hazard_by_room.end()) ? it->second : nullptr;

        const VictimScoringOutput scored = strategy_->score(v, room_hazard);

        VictimProfile updated = v;
        updated.bucket = scored.bucket;
        updated.priority_score = scored.priority_score;
        updated.survivability = scored.survivability;
        updated.estimated_rescue_time_s = scored.estimated_rescue_time_s;
        updated.danger_index = scored.danger_index;
        result.prioritized_victims.push_back(updated);

        MissionDecision decision{};
        decision.decision_id = next_decision_id++;
        decision.confidence_score = scored.confidence_score;
        decision.evidence_list = scored.evidence;
        if (decision.evidence_list.empty()) {
            decision.evidence_list.push_back("victim_id=" + std::to_string(v.victim_id.value()));
        }
        if (room_hazard != nullptr) {
            decision.supporting_hazards.push_back(room_hazard->room_id.value());
        }
        decision.reason_codes = scored.reasons;
        if (decision.reason_codes.empty()) {
            decision.reason_codes.push_back(MissionReason{
                "VICTIM_PRIORITIZED",
                "Victim scored by prioritization strategy",
                "victim_prioritization"});
        }
        decision.decision_timestamp = timestamp;
        decision.decision_version = version;
        decision.decision_source = strategy_->strategy_name();
        result.decisions.push_back(std::move(decision));

        const auto bucket_idx = static_cast<std::size_t>(scored.bucket);
        if (bucket_idx < kVictimPriorityBucketCount) {
            ++result.summary.bucket_counts[bucket_idx];
        }
        if (scored.bucket != VictimPriorityBucket::AlreadySafe &&
            scored.bucket != VictimPriorityBucket::AlreadyRescued) {
            ++result.summary.active_victims;
        }
        sum_survivability += scored.survivability;
        sum_confidence += scored.confidence_score;
        if (scored.danger_index > max_danger) {
            max_danger = scored.danger_index;
        }
    }

    // Deterministic priority queue ordering
    std::sort(
        result.prioritized_victims.begin(),
        result.prioritized_victims.end(),
        [](const VictimProfile& a, const VictimProfile& b) {
            const int rank_a = bucket_urgency_rank(a.bucket);
            const int rank_b = bucket_urgency_rank(b.bucket);
            const bool a_terminal = (rank_a >= 6);
            const bool b_terminal = (rank_b >= 6);
            if (a_terminal != b_terminal) {
                return !a_terminal;
            }
            if (!a_terminal) {
                if (a.priority_score != b.priority_score) {
                    return a.priority_score > b.priority_score;
                }
                if (rank_a != rank_b) {
                    return rank_a < rank_b;
                }
                if (a.danger_index != b.danger_index) {
                    return a.danger_index > b.danger_index;
                }
                if (a.survivability != b.survivability) {
                    return a.survivability < b.survivability;
                }
            }
            return a.victim_id.value() < b.victim_id.value();
        });

    result.summary.total_victims = victims.size();
    if (!victims.empty()) {
        const double denom = static_cast<double>(victims.size());
        result.summary.average_survivability = sum_survivability / denom;
        result.summary.average_confidence = sum_confidence / denom;
        result.summary.max_danger_index = max_danger;
    }

    return result;
}

std::vector<VictimProfile> VictimPrioritizationEngine::top_k_active(
    const VictimPrioritizationResult& result,
    std::size_t k) const {
    std::vector<VictimProfile> out;
    out.reserve(std::min(k, result.summary.active_victims));
    for (const auto& v : result.prioritized_victims) {
        if (out.size() >= k) {
            break;
        }
        if (v.bucket != VictimPriorityBucket::AlreadySafe &&
            v.bucket != VictimPriorityBucket::AlreadyRescued) {
            out.push_back(v);
        }
    }
    return out;
}

} // namespace firevision::mission::victim
