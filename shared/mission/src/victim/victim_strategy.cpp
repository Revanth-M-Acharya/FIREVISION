#include "firevision/mission/victim/victim_strategy.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace firevision::mission::victim {
namespace {

[[nodiscard]] double clamp01(double value) noexcept {
    if (!std::isfinite(value)) {
        return 0.0;
    }
    return std::clamp(value, 0.0, 1.0);
}

[[nodiscard]] double clamp_score(double value) noexcept {
    if (!std::isfinite(value)) {
        return 0.0;
    }
    return std::clamp(value, 0.0, 100.0);
}

[[nodiscard]] double non_negative(double value) noexcept {
    if (!std::isfinite(value) || value < 0.0) {
        return 0.0;
    }
    return value;
}

} // namespace

std::string RuleBasedVictimScoringStrategy::strategy_name() const {
    return "RuleBasedVictimScoringStrategy";
}

VictimScoringOutput RuleBasedVictimScoringStrategy::score(
    const VictimProfile& victim,
    const sensors::RoomHazardAssessment* room_hazard) const {
    VictimScoringOutput out{};

    if (victim.rescued) {
        out.bucket = VictimPriorityBucket::AlreadyRescued;
        out.priority_score = 0.0;
        out.survivability = 1.0;
        out.estimated_rescue_time_s = 0.0;
        out.danger_index = 0.0;
        out.confidence_score = room_hazard != nullptr ? clamp01(room_hazard->confidence) : 1.0;
        out.reasons.push_back(MissionReason{
            "VICTIM_ALREADY_RESCUED",
            "Occupant marked as already rescued",
            "victim_prioritization"});
        out.evidence.push_back("victim.rescued=true");
        return out;
    }

    if (victim.safe) {
        out.bucket = VictimPriorityBucket::AlreadySafe;
        out.priority_score = 0.0;
        out.survivability = 1.0;
        out.estimated_rescue_time_s = 0.0;
        out.danger_index = 0.0;
        out.confidence_score = room_hazard != nullptr ? clamp01(room_hazard->confidence) : 1.0;
        out.reasons.push_back(MissionReason{
            "VICTIM_ALREADY_SAFE",
            "Occupant is in a safe egress or refuge state",
            "victim_prioritization"});
        out.evidence.push_back("victim.safe=true");
        return out;
    }

    // Normalize local victim environmental exposures
    const double local_heat = clamp01((non_negative(victim.temperature_k) - 293.15) / 350.0);
    const double local_smoke = clamp01(non_negative(victim.smoke_density));
    const double local_co = clamp01(non_negative(victim.co_ppm) / 1200.0);
    const double local_collapse = clamp01(non_negative(victim.collapse_risk));
    const double local_vis_risk =
        clamp01(1.0 - (std::clamp(non_negative(victim.visibility_m), 0.0, 30.0) / 30.0));
    const double medical = clamp01(non_negative(victim.medical_severity));
    const double distance_m = non_negative(victim.distance_to_exit_m);
    const double distance_norm = clamp01(distance_m / 120.0);

    // Combine with room hazard assessment when available (conservative max)
    const double heat_risk =
        room_hazard != nullptr ? std::max(local_heat, clamp01(room_hazard->heat_score)) : local_heat;
    const double smoke_risk =
        room_hazard != nullptr ? std::max(local_smoke, clamp01(room_hazard->smoke_score)) : local_smoke;
    const double co_risk =
        room_hazard != nullptr ? std::max(local_co, clamp01(room_hazard->co_score)) : local_co;
    const double collapse_risk =
        room_hazard != nullptr ? std::max(local_collapse, clamp01(room_hazard->collapse_risk))
                               : local_collapse;
    const double vis_risk =
        room_hazard != nullptr ? std::max(local_vis_risk, clamp01(room_hazard->visibility_risk_score))
                               : local_vis_risk;

    const double env_danger = clamp01(
        (weights_.heat_weight * heat_risk) +
        (weights_.smoke_weight * smoke_risk) +
        (weights_.co_weight * co_risk) +
        (weights_.collapse_weight * collapse_risk) +
        (0.10 * vis_risk));
    const double weighted_danger = clamp01(
        env_danger + (weights_.medical_weight * medical) + (weights_.distance_weight * distance_norm));

    double danger_index = weighted_danger;
    if (victim.trapped || !victim.accessible) {
        danger_index = clamp01(danger_index + 0.12);
    }
    if (victim.collapsed) {
        danger_index = clamp01(danger_index + 0.15);
    }
    if (room_hazard != nullptr && !room_hazard->tenable) {
        danger_index = clamp01(std::max(danger_index, 0.85));
    }

    double raw_score = danger_index * 85.0 + (medical * 15.0);
    if (victim.trapped) {
        raw_score += weights_.trapped_bonus_score;
    }
    if (victim.collapsed) {
        raw_score += weights_.collapsed_bonus_score;
    }
    if (!victim.accessible) {
        raw_score += weights_.inaccessible_bonus_score;
    }
    if (victim.missing) {
        raw_score = std::max(raw_score, weights_.missing_base_score + (danger_index * 30.0));
    }
    const double priority_score = clamp_score(raw_score);

    // Survivability decreases with environmental danger, medical severity, and entrapment
    double surv = 1.0 - (0.65 * danger_index + 0.25 * medical + 0.10 * distance_norm);
    if (victim.collapsed) {
        surv -= 0.12;
    }
    if (victim.trapped) {
        surv -= 0.08;
    }
    const double survivability = clamp01(surv);

    // Estimated rescue time (seconds): travel + smoke/visibility slowdown + extrication/medical load
    const double speed_mps = std::max(0.25, 1.35 * (1.0 - 0.55 * vis_risk) * (1.0 - 0.35 * smoke_risk));
    double rescue_s = 15.0 + (distance_m / speed_mps);
    if (!victim.accessible || victim.trapped) {
        rescue_s += 90.0;
    }
    if (victim.collapsed) {
        rescue_s += 60.0;
    }
    if (victim.missing) {
        rescue_s += 120.0;
    }
    rescue_s += medical * 45.0;
    const double estimated_rescue_time_s = non_negative(rescue_s);

    // Determine bucket
    VictimPriorityBucket bucket = VictimPriorityBucket::Low;
    if (victim.missing) {
        bucket = VictimPriorityBucket::Missing;
        out.reasons.push_back(MissionReason{
            "VICTIM_MISSING",
            "Occupant location uncertain or missing; elevated search priority",
            "victim_prioritization"});
    } else if (victim.trapped || !victim.accessible || victim.collapsed) {
        bucket = VictimPriorityBucket::Trapped;
        out.reasons.push_back(MissionReason{
            "VICTIM_TRAPPED_OR_IMMOBILIZED",
            "Occupant is trapped, collapsed, or inaccessible without extrication",
            "victim_prioritization"});
    } else if (priority_score >= weights_.critical_threshold || danger_index >= 0.78) {
        bucket = VictimPriorityBucket::Critical;
        out.reasons.push_back(MissionReason{
            "VICTIM_CRITICAL_HAZARD",
            "Critical hazard exposure or survivability degradation",
            "victim_prioritization"});
    } else if (priority_score >= weights_.high_threshold) {
        bucket = VictimPriorityBucket::High;
        out.reasons.push_back(MissionReason{
            "VICTIM_HIGH_PRIORITY",
            "High rescue urgency due to elevated hazard or medical load",
            "victim_prioritization"});
    } else if (priority_score >= weights_.medium_threshold) {
        bucket = VictimPriorityBucket::Medium;
        out.reasons.push_back(MissionReason{
            "VICTIM_MEDIUM_PRIORITY",
            "Moderate rescue urgency",
            "victim_prioritization"});
    } else {
        bucket = VictimPriorityBucket::Low;
        out.reasons.push_back(MissionReason{
            "VICTIM_LOW_PRIORITY",
            "Low immediate hazard; monitor or staged evacuation",
            "victim_prioritization"});
    }

    double confidence = room_hazard != nullptr ? clamp01(room_hazard->confidence) : 0.85;
    if (victim.missing) {
        confidence = clamp01(confidence * 0.75);
    }

    std::ostringstream ev;
    ev << "priority_score=" << priority_score
       << ";danger_index=" << danger_index
       << ";survivability=" << survivability
       << ";rescue_time_s=" << estimated_rescue_time_s;
    out.evidence.push_back(ev.str());
    if (room_hazard != nullptr && !room_hazard->dominant_threat.empty()) {
        out.evidence.push_back("room_dominant_threat=" + room_hazard->dominant_threat);
    }

    out.bucket = bucket;
    out.priority_score = priority_score;
    out.survivability = survivability;
    out.estimated_rescue_time_s = estimated_rescue_time_s;
    out.danger_index = danger_index;
    out.confidence_score = confidence;
    return out;
}

} // namespace firevision::mission::victim
