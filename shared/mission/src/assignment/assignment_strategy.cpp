#include "firevision/mission/assignment/assignment_strategy.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace firevision::mission::assignment {
namespace {

[[nodiscard]] double clamp01(double value) noexcept {
    if (!std::isfinite(value)) {
        return 0.0;
    }
    return std::clamp(value, 0.0, 1.0);
}

[[nodiscard]] double non_negative(double value) noexcept {
    if (!std::isfinite(value) || value < 0.0) {
        return 0.0;
    }
    return value;
}

[[nodiscard]] double distance_3d(
    const geometry::Point3D& a,
    const geometry::Point3D& b) noexcept {
    const double dx = a.x - b.x;
    const double dy = a.y - b.y;
    const double dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

} // namespace

std::string RuleBasedAssignmentStrategy::strategy_name() const {
    return "RuleBasedAssignmentStrategy";
}

AssignmentCandidateScore RuleBasedAssignmentStrategy::evaluate_candidate(
    const ResponderProfile& responder,
    const MissionState& mission,
    const geometry::Point3D& target_position,
    double estimated_route_cost_s,
    const std::vector<sensors::RoomHazardAssessment>& hazards) const {
    AssignmentCandidateScore out{};
    out.responder_id = responder.responder_id;
    out.distance_m = non_negative(distance_3d(responder.position, target_position));

    const double mission_duration_s =
        non_negative(mission.objective.target_duration_s) + non_negative(estimated_route_cost_s);
    out.estimated_scba_margin_s = responder.scba_remaining_s - mission_duration_s;

    auto reject = [&](const std::string& code, const std::string& msg) {
        out.eligible = false;
        out.suitability_score = 0.0;
        out.rejection_reason = msg;
        out.reasons.push_back(MissionReason{code, msg, "firefighter_assignment"});
        out.evidence.push_back("rejected:" + msg);
        return out;
    };

    if (!responder.available) {
        return reject("RESPONDER_UNAVAILABLE", "Responder marked unavailable");
    }
    if (!responder.scba_unit_ok) {
        return reject("SCBA_FAULT", "Responder SCBA unit fault");
    }
    if (!responder.pass_armed) {
        return reject("PASS_DISARMED", "Responder PASS alarm not armed");
    }
    if (responder.current_status == sensors::FirefighterMissionStatus::EmergencyMayday ||
        responder.current_status == sensors::FirefighterMissionStatus::Exiting) {
        return reject("RESPONDER_STATUS_INELIGIBLE", "Responder in Mayday or Exiting status");
    }
    if (responder.biometric_health == sensors::FirefighterBiometricHealth::MedicalAlert ||
        responder.biometric_health == sensors::FirefighterBiometricHealth::CriticalIncapacitated ||
        responder.biometric_health == sensors::FirefighterBiometricHealth::PassAlarmTriggered) {
        return reject("BIOMETRIC_ALERT", "Responder biometric health critical or alert");
    }
    if (responder.heart_rate_bpm > weights_.max_heart_rate_bpm ||
        responder.core_temperature_c > weights_.max_core_temp_c) {
        return reject("BIOMETRIC_THRESHOLD_EXCEEDED", "Responder heart rate or core temp exceeded");
    }
    if (responder.active_mission_count >= weights_.max_active_missions_per_responder) {
        return reject("WORKLOAD_OVERLOAD_CAP", "Responder reached maximum active mission cap");
    }
    if (responder.scba_pressure_bar < weights_.min_scba_bar) {
        return reject("SCBA_PRESSURE_LOW", "Responder SCBA pressure below safety minimum");
    }
    if (out.estimated_scba_margin_s < mission.constraints.min_scba_margin_s) {
        return reject("SCBA_MARGIN_INSUFFICIENT", "Responder SCBA air margin below mission minimum");
    }
    if (mission.constraints.require_thermal_imager && !responder.thermal_imager_ok) {
        return reject("MISSING_THERMAL_IMAGER", "Mission requires operational thermal imager");
    }
    if (mission.constraints.require_forcible_entry && !responder.forcible_entry_tool) {
        return reject("MISSING_FORCIBLE_ENTRY", "Mission requires forcible entry tool");
    }

    // Check target room hazard exposure against mission max_exposure_risk
    double target_hazard = 0.0;
    for (const auto& h : hazards) {
        if (h.room_id == mission.objective.target_room_id) {
            target_hazard = clamp01(h.hazard_score);
            break;
        }
    }
    if (target_hazard > mission.constraints.max_exposure_risk &&
        mission.priority != MissionPriority::ImmediateLifeSafety) {
        return reject("EXPOSURE_RISK_EXCEEDED", "Target room hazard exceeds max_exposure_risk");
    }

    // Score components normalized to [0.0, 1.0]
    const double scba_norm = clamp01(out.estimated_scba_margin_s / 1800.0);
    const double dist_norm = 1.0 - clamp01(out.distance_m / 150.0);
    const double workload_ratio =
        static_cast<double>(responder.active_mission_count) /
        static_cast<double>(std::max<std::uint32_t>(1U, weights_.max_active_missions_per_responder));
    const double workload_norm = 1.0 - clamp01(workload_ratio);

    double biometric_norm = 1.0;
    if (responder.biometric_health == sensors::FirefighterBiometricHealth::ElevatedStrain) {
        biometric_norm = 0.70;
    } else if (responder.biometric_health == sensors::FirefighterBiometricHealth::HeatStressWarning) {
        biometric_norm = 0.45;
    }

    double equip_norm = 0.5;
    if (responder.thermal_imager_ok) {
        equip_norm += 0.25;
    }
    if (responder.forcible_entry_tool) {
        equip_norm += 0.25;
    }

    const double weighted = clamp01(
        (weights_.scba_weight * scba_norm) +
        (weights_.distance_weight * dist_norm) +
        (weights_.workload_weight * workload_norm) +
        (weights_.biometric_weight * biometric_norm) +
        (weights_.equipment_weight * equip_norm));

    out.eligible = true;
    out.suitability_score = weighted * 100.0;
    out.workload_score = clamp01(workload_ratio + 0.25);
    out.confidence_score = 0.92;
    out.reasons.push_back(MissionReason{
        "RESPONDER_ELIGIBLE_RANKED",
        "Responder passed SCBA, biometric, equipment, and workload checks",
        "firefighter_assignment"});

    std::ostringstream ev;
    ev << "suitability=" << out.suitability_score
       << ";scba_margin_s=" << out.estimated_scba_margin_s
       << ";distance_m=" << out.distance_m
       << ";active_missions=" << responder.active_mission_count;
    out.evidence.push_back(ev.str());
    return out;
}

} // namespace firevision::mission::assignment
