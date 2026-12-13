#include "firevision/mission/recommendations/recommendation_strategy.hpp"

#include <algorithm>
#include <set>
#include <sstream>
#include <unordered_set>

namespace firevision::mission::recommendations {
namespace {

[[nodiscard]] MissionRecommendation make_rec(
    std::uint64_t id,
    CommandRecommendationKind kind,
    MissionPriority priority,
    double confidence,
    domain::ids::FloorId floor_id,
    domain::ids::RoomId room_id,
    domain::ids::ZoneId zone_id,
    const std::string& reason_code,
    const std::string& reason,
    const std::string& evidence,
    const MissionRisk& risk,
    const RecommendationContext& ctx) {
    MissionRecommendation r{};
    r.recommendation_id = id;
    r.kind = kind;
    r.command.command_id = id;
    r.command.kind = kind;
    r.command.target_floor_id = floor_id;
    r.command.target_room_id = room_id;
    r.command.target_zone_id = zone_id;
    r.command.advisory_only = true;
    r.command.reason = reason;
    r.command.priority = priority;
    r.command.confidence = std::clamp(confidence, 0.0, 1.0);

    r.reason = reason;
    r.confidence = r.command.confidence;
    r.evidence_list.push_back(evidence);
    if (room_id.is_valid()) {
        r.supporting_hazards.push_back(room_id.value());
    }
    r.reason_codes.push_back(MissionReason{reason_code, reason, "command_recommendation"});
    r.priority = priority;
    r.risk = risk;
    r.recommendation_version =
        ctx.mission_snapshot.versions.recommendation_version > 0U
            ? ctx.mission_snapshot.versions.recommendation_version
            : 1U;
    r.issued_at = ctx.input.timestamp;
    return r;
}

} // namespace

std::string RuleBasedRecommendationStrategy::strategy_name() const {
    return "RuleBasedRecommendationStrategy";
}

std::vector<MissionRecommendation> RuleBasedRecommendationStrategy::generate(
    const RecommendationContext& ctx) const {
    std::vector<MissionRecommendation> out;
    std::uint64_t next_id = 1U;

    const auto& in = ctx.input;
    const auto& snap = ctx.mission_snapshot;

    std::unordered_set<std::uint64_t> hazardous_floors;

    // 1. Responder safety -> ImmediateWithdrawal & RequestMedical
    for (const auto& ff : in.responders) {
        const bool critical_ff =
            (ff.current_status == sensors::FirefighterMissionStatus::EmergencyMayday ||
             ff.biometric_health == sensors::FirefighterBiometricHealth::CriticalIncapacitated ||
             ff.biometric_health == sensors::FirefighterBiometricHealth::PassAlarmTriggered ||
             ff.scba_remaining_s < 240.0);
        if (critical_ff) {
            MissionRisk rk{};
            rk.scba_depletion_risk = ff.scba_remaining_s < 240.0 ? 0.90 : 0.40;
            rk.composite_risk = 0.95;
            out.push_back(make_rec(
                next_id++,
                CommandRecommendationKind::ImmediateWithdrawal,
                MissionPriority::ImmediateLifeSafety,
                0.96,
                ff.floor_id,
                ff.room_id,
                domain::ids::ZoneId{},
                "REC_IMMEDIATE_WITHDRAWAL_RESPONDER",
                "Recommend immediate withdrawal of responder " + ff.callsign,
                "responder_id=" + std::to_string(ff.responder_id.value()) +
                    ";scba_s=" + std::to_string(ff.scba_remaining_s),
                rk,
                ctx));
        }
        if (ff.biometric_health == sensors::FirefighterBiometricHealth::MedicalAlert ||
            ff.biometric_health == sensors::FirefighterBiometricHealth::CriticalIncapacitated) {
            MissionRisk rk{};
            rk.composite_risk = 0.85;
            out.push_back(make_rec(
                next_id++,
                CommandRecommendationKind::RequestMedical,
                MissionPriority::Critical,
                0.93,
                ff.floor_id,
                ff.room_id,
                domain::ids::ZoneId{},
                "REC_MEDICAL_RESPONDER",
                "Recommend medical standby for responder " + ff.callsign,
                "responder_id=" + std::to_string(ff.responder_id.value()),
                rk,
                ctx));
        }
    }

    // 2. Room hazards -> EvacuateFloor, CloseElevator, VentilateArea, SearchRoom, DelayEntry
    std::set<std::uint64_t> evacuated_floors;
    std::set<std::uint64_t> elevator_closed_floors;
    for (const auto& h : in.hazard_assessments) {
        MissionRisk rk{};
        rk.exposure_risk = h.hazard_score;
        rk.collapse_risk = h.collapse_risk;
        rk.thermal_risk = h.heat_score;
        rk.smoke_toxicity_risk = std::max(h.smoke_score, h.co_score);
        rk.composite_risk = h.hazard_score;

        if (!h.tenable || h.hazard_score >= 0.65) {
            hazardous_floors.insert(h.floor_id.value());
            if (h.floor_id.is_valid() &&
                evacuated_floors.insert(h.floor_id.value()).second) {
                out.push_back(make_rec(
                    next_id++,
                    CommandRecommendationKind::EvacuateFloor,
                    MissionPriority::ImmediateLifeSafety,
                    h.confidence,
                    h.floor_id,
                    h.room_id,
                    h.zone_id,
                    "REC_EVACUATE_FLOOR",
                    "Recommend immediate evacuation of floor " +
                        std::to_string(h.floor_id.value()),
                    "room_id=" + std::to_string(h.room_id.value()) +
                        ";hazard=" + std::to_string(h.hazard_score),
                    rk,
                    ctx));
            }
        }

        if ((!h.tenable || h.hazard_score >= 0.40) && h.floor_id.is_valid() &&
            elevator_closed_floors.insert(h.floor_id.value()).second) {
            out.push_back(make_rec(
                next_id++,
                CommandRecommendationKind::CloseElevator,
                MissionPriority::High,
                h.confidence,
                h.floor_id,
                domain::ids::RoomId{},
                h.zone_id,
                "REC_CLOSE_ELEVATOR",
                "Recommend recalling and closing elevators on affected floor",
                "floor_id=" + std::to_string(h.floor_id.value()) +
                    ";hazard=" + std::to_string(h.hazard_score),
                rk,
                ctx));
        }

        if (h.smoke_score >= 0.55 && h.heat_score < 0.70) {
            out.push_back(make_rec(
                next_id++,
                CommandRecommendationKind::VentilateArea,
                MissionPriority::Medium,
                h.confidence,
                h.floor_id,
                h.room_id,
                h.zone_id,
                "REC_VENTILATE_AREA",
                "Recommend controlled smoke ventilation in room " +
                    std::to_string(h.room_id.value()),
                "smoke_score=" + std::to_string(h.smoke_score) +
                    ";heat_score=" + std::to_string(h.heat_score),
                rk,
                ctx));
        }

        if (h.confidence < 0.70) {
            out.push_back(make_rec(
                next_id++,
                CommandRecommendationKind::SearchRoom,
                MissionPriority::High,
                0.75,
                h.floor_id,
                h.room_id,
                h.zone_id,
                "REC_SEARCH_LOW_CONFIDENCE_ROOM",
                "Recommend visual/thermal search of low-confidence room " +
                    std::to_string(h.room_id.value()),
                "room_confidence=" + std::to_string(h.confidence),
                rk,
                ctx));
        }

        if (h.collapse_risk >= 0.75 || h.explosion_risk >= 0.65) {
            out.push_back(make_rec(
                next_id++,
                CommandRecommendationKind::DelayEntry,
                MissionPriority::Critical,
                h.confidence,
                h.floor_id,
                h.room_id,
                h.zone_id,
                "REC_DELAY_ENTRY_COLLAPSE_OR_EXPLOSION",
                "Recommend delaying interior entry pending structural/blast assessment",
                "collapse_risk=" + std::to_string(h.collapse_risk) +
                    ";explosion_risk=" + std::to_string(h.explosion_risk),
                rk,
                ctx));
        }
    }

    // 3. Zone isolation -> SealZone
    for (const auto& z : in.zones) {
        if (!z.isolated && (!z.tenable || z.hazard_score >= 0.50)) {
            MissionRisk rk{};
            rk.exposure_risk = z.hazard_score;
            rk.composite_risk = z.hazard_score;
            out.push_back(make_rec(
                next_id++,
                CommandRecommendationKind::SealZone,
                MissionPriority::High,
                0.90,
                z.floor_id,
                z.room_ids.empty() ? domain::ids::RoomId{} : z.room_ids.front(),
                z.zone_id,
                "REC_SEAL_ZONE",
                "Recommend sealing fire/smoke barriers for zone " +
                    std::to_string(z.zone_id.value()),
                "zone_id=" + std::to_string(z.zone_id.value()) +
                    ";hazard=" + std::to_string(z.hazard_score),
                rk,
                ctx));
        }
    }

    // 4. Victims -> RequestMedical, SearchRoom
    for (const auto& v : in.victims) {
        if (v.rescued || v.safe) {
            continue;
        }
        if (v.medical_severity >= 0.50 || v.collapsed) {
            MissionRisk rk{};
            rk.composite_risk = std::max(v.danger_index, v.medical_severity);
            out.push_back(make_rec(
                next_id++,
                CommandRecommendationKind::RequestMedical,
                MissionPriority::Critical,
                0.91,
                v.floor_id,
                v.room_id,
                domain::ids::ZoneId{},
                "REC_REQUEST_MEDICAL_VICTIM",
                "Recommend EMS/medical staging for injured occupant " +
                    std::to_string(v.victim_id.value()),
                "victim_id=" + std::to_string(v.victim_id.value()) +
                    ";medical_severity=" + std::to_string(v.medical_severity),
                rk,
                ctx));
        }
        if (v.missing) {
            MissionRisk rk{};
            rk.composite_risk = 0.70;
            out.push_back(make_rec(
                next_id++,
                CommandRecommendationKind::SearchRoom,
                MissionPriority::Critical,
                0.85,
                v.floor_id,
                v.room_id,
                domain::ids::ZoneId{},
                "REC_SEARCH_MISSING_VICTIM",
                "Recommend targeted search for missing occupant " +
                    std::to_string(v.victim_id.value()),
                "victim_id=" + std::to_string(v.victim_id.value()) + ";missing=true",
                rk,
                ctx));
        }
    }

    // 5. Graph nodes -> AvoidCorridor & UseStaircase
    for (const auto& node : in.graph_nodes) {
        const sensors::RoomHazardAssessment* nh = nullptr;
        for (const auto& h : in.hazard_assessments) {
            if (h.room_id == node.room_id) {
                nh = &h;
                break;
            }
        }
        if (node.kind == sensors::DecisionNodeKind::Corridor && nh != nullptr &&
            (!nh->tenable || nh->hazard_score >= 0.65)) {
            MissionRisk rk{};
            rk.exposure_risk = nh->hazard_score;
            rk.composite_risk = nh->hazard_score;
            out.push_back(make_rec(
                next_id++,
                CommandRecommendationKind::AvoidCorridor,
                MissionPriority::High,
                nh->confidence,
                node.floor_id,
                node.room_id,
                node.zone_id,
                "REC_AVOID_CORRIDOR",
                "Recommend avoiding hazardous corridor node " + std::to_string(node.node_id),
                "node_id=" + std::to_string(node.node_id) +
                    ";hazard=" + std::to_string(nh->hazard_score),
                rk,
                ctx));
        }
        if (node.kind == sensors::DecisionNodeKind::Stairwell &&
            (nh == nullptr || (nh->tenable && nh->hazard_score < 0.45)) &&
            !hazardous_floors.empty()) {
            MissionRisk rk{};
            rk.exposure_risk = nh != nullptr ? nh->hazard_score : 0.05;
            rk.composite_risk = rk.exposure_risk;
            out.push_back(make_rec(
                next_id++,
                CommandRecommendationKind::UseStaircase,
                MissionPriority::High,
                nh != nullptr ? nh->confidence : 0.90,
                node.floor_id,
                node.room_id,
                node.zone_id,
                "REC_USE_STAIRCASE",
                "Recommend protected stairwell egress via node " + std::to_string(node.node_id),
                "stairwell_node=" + std::to_string(node.node_id),
                rk,
                ctx));
        }
    }

    // 6. Queued/unassigned high-priority missions -> DeployAdditionalCrew
    std::size_t queued_count = 0U;
    for (const auto& m : snap.mission_list) {
        if (m.status == MissionStatus::Queued) {
            ++queued_count;
        }
    }
    if (queued_count > 0U) {
        MissionRisk rk{};
        rk.composite_risk = 0.80;
        out.push_back(make_rec(
            next_id++,
            CommandRecommendationKind::DeployAdditionalCrew,
            MissionPriority::Critical,
            0.94,
            domain::ids::FloorId{},
            domain::ids::RoomId{},
            domain::ids::ZoneId{},
            "REC_DEPLOY_ADDITIONAL_CREW",
            "Recommend requesting mutual-aid / additional crew for queued missions",
            "queued_missions=" + std::to_string(queued_count),
            rk,
            ctx));
    }

    return out;
}

} // namespace firevision::mission::recommendations
