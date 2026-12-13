#include "firevision/mission/replanning/dynamic_replanning_engine.hpp"

#include <cmath>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace firevision::mission::replanning {
namespace {

[[nodiscard]] std::string mission_key(const MissionState& m) {
    return std::to_string(static_cast<int>(m.kind)) + ":" +
           std::to_string(m.objective.target_room_id.value()) + ":" +
           std::to_string(m.objective.target_victim_id.value()) + ":" +
           std::to_string(m.objective.target_zone_id.value());
}

} // namespace

std::vector<ReplanTriggerEvent> DynamicReplanningEngine::detect_triggers(
    const MissionInputSnapshot& previous_input,
    const MissionInputSnapshot& current_input,
    const MissionSnapshot& previous_snapshot) const {
    std::vector<ReplanTriggerEvent> triggers;

    // 1. Index previous room hazards
    std::unordered_map<std::uint64_t, const sensors::RoomHazardAssessment*> prev_hazards;
    prev_hazards.reserve(previous_input.hazard_assessments.size());
    for (const auto& h : previous_input.hazard_assessments) {
        prev_hazards[h.room_id.value()] = &h;
    }

    for (const auto& h : current_input.hazard_assessments) {
        const auto it = prev_hazards.find(h.room_id.value());
        if (it == prev_hazards.end()) {
            if (h.hazard_score >= thresholds_.hazard_delta_threshold || !h.tenable) {
                triggers.push_back(ReplanTriggerEvent{
                    ReplanTriggerKind::FireSpread,
                    h.room_id.value(),
                    "New hazardous room detected",
                    h.hazard_score});
            }
            continue;
        }
        const auto* ph = it->second;
        if (h.collapse_risk >= thresholds_.collapse_risk_threshold &&
            ph->collapse_risk < thresholds_.collapse_risk_threshold) {
            triggers.push_back(ReplanTriggerEvent{
                ReplanTriggerKind::ExplosionOrCollapse,
                h.room_id.value(),
                "Room collapse risk exceeded critical threshold",
                h.collapse_risk});
        } else if (std::abs(h.hazard_score - ph->hazard_score) >= thresholds_.hazard_delta_threshold ||
                   (ph->tenable && !h.tenable)) {
            triggers.push_back(ReplanTriggerEvent{
                ReplanTriggerKind::FireSpread,
                h.room_id.value(),
                "Room hazard escalated or became untenable",
                h.hazard_score});
        }
        if ((ph->confidence - h.confidence) >= thresholds_.confidence_drop_threshold) {
            triggers.push_back(ReplanTriggerEvent{
                ReplanTriggerKind::SensorConfidenceChange,
                h.room_id.value(),
                "Room sensor confidence dropped significantly",
                1.0 - h.confidence});
        }
    }

    // 2. Victim movement / status change
    std::unordered_map<std::uint64_t, const VictimProfile*> prev_victims;
    prev_victims.reserve(previous_input.victims.size());
    for (const auto& v : previous_input.victims) {
        prev_victims[v.victim_id.value()] = &v;
    }
    for (const auto& v : current_input.victims) {
        const auto it = prev_victims.find(v.victim_id.value());
        if (it == prev_victims.end()) {
            triggers.push_back(ReplanTriggerEvent{
                ReplanTriggerKind::VictimMovement,
                v.victim_id.value(),
                "New victim detected",
                0.85});
            continue;
        }
        const auto* pv = it->second;
        if (v.room_id != pv->room_id || v.trapped != pv->trapped ||
            v.missing != pv->missing || v.collapsed != pv->collapsed ||
            v.rescued != pv->rescued || v.safe != pv->safe) {
            triggers.push_back(ReplanTriggerEvent{
                ReplanTriggerKind::VictimMovement,
                v.victim_id.value(),
                "Victim location or medical/entrapment state changed",
                0.80});
        }
    }

    // 3. Assigned firefighter unavailability
    std::unordered_set<std::uint64_t> assigned_ff;
    for (const auto& asg : previous_snapshot.assignments) {
        assigned_ff.insert(asg.primary_firefighter_id.value());
        for (const auto bid : asg.backup_firefighter_ids) {
            assigned_ff.insert(bid.value());
        }
        if (asg.rit_firefighter_id.is_valid()) {
            assigned_ff.insert(asg.rit_firefighter_id.value());
        }
    }
    for (const auto& r : current_input.responders) {
        if (assigned_ff.find(r.responder_id.value()) == assigned_ff.end()) {
            continue;
        }
        const bool bad_health =
            (r.biometric_health == sensors::FirefighterBiometricHealth::MedicalAlert ||
             r.biometric_health == sensors::FirefighterBiometricHealth::CriticalIncapacitated ||
             r.biometric_health == sensors::FirefighterBiometricHealth::PassAlarmTriggered);
        const bool bad_status =
            (r.current_status == sensors::FirefighterMissionStatus::EmergencyMayday ||
             r.current_status == sensors::FirefighterMissionStatus::Exiting);
        if (!r.available || !r.scba_unit_ok || bad_health || bad_status ||
            r.scba_remaining_s < thresholds_.min_scba_margin_s) {
            triggers.push_back(ReplanTriggerEvent{
                ReplanTriggerKind::FirefighterUnavailable,
                r.responder_id.value(),
                "Assigned responder became unavailable, Mayday, or low air",
                0.95});
        }
    }

    // 4. Route edge manual block or newly blocked room along active route
    std::unordered_map<std::uint64_t, bool> prev_edge_blocked;
    prev_edge_blocked.reserve(previous_input.graph_edges.size());
    for (const auto& e : previous_input.graph_edges) {
        prev_edge_blocked[e.edge_id] = e.manual_blocked;
    }
    for (const auto& e : current_input.graph_edges) {
        const auto it = prev_edge_blocked.find(e.edge_id);
        if (e.manual_blocked && (it == prev_edge_blocked.end() || !it->second)) {
            triggers.push_back(ReplanTriggerEvent{
                ReplanTriggerKind::RouteBlocked,
                e.edge_id,
                "Graph edge became manually blocked",
                0.90});
        }
    }

    return triggers;
}

std::vector<MissionDiff> DynamicReplanningEngine::compute_diffs(
    const MissionSnapshot& old_snapshot,
    const MissionSnapshot& new_snapshot,
    const std::vector<ReplanTriggerEvent>& triggers) const {
    std::vector<MissionDiff> diffs;
    std::string trigger_summary = "Simulation delta";
    if (!triggers.empty()) {
        trigger_summary = std::string(to_string(triggers.front().kind)) + ": " +
                          triggers.front().detail;
    }

    std::unordered_map<std::string, const MissionState*> old_by_key;
    old_by_key.reserve(old_snapshot.mission_list.size());
    for (const auto& m : old_snapshot.mission_list) {
        old_by_key[mission_key(m)] = &m;
    }

    std::unordered_map<std::string, const MissionState*> new_by_key;
    new_by_key.reserve(new_snapshot.mission_list.size());
    for (const auto& m : new_snapshot.mission_list) {
        new_by_key[mission_key(m)] = &m;
    }

    for (const auto& nm : new_snapshot.mission_list) {
        const std::string k = mission_key(nm);
        const auto it = old_by_key.find(k);
        if (it == old_by_key.end()) {
            diffs.push_back(MissionDiff{
                MissionDiffKind::Added,
                std::nullopt,
                nm,
                trigger_summary,
                nm.decision.confidence_score});
        } else {
            const MissionState& om = *it->second;
            if (om.priority != nm.priority || om.status != nm.status ||
                std::abs(om.risk.composite_risk - nm.risk.composite_risk) > 0.05) {
                diffs.push_back(MissionDiff{
                    MissionDiffKind::Modified,
                    om,
                    nm,
                    trigger_summary,
                    nm.decision.confidence_score});
            }
        }
    }

    for (const auto& om : old_snapshot.mission_list) {
        const std::string k = mission_key(om);
        if (new_by_key.find(k) == new_by_key.end()) {
            diffs.push_back(MissionDiff{
                MissionDiffKind::Removed,
                om,
                std::nullopt,
                trigger_summary,
                om.decision.confidence_score});
        }
    }

    return diffs;
}

ReplanResult DynamicReplanningEngine::evaluate_and_replan(
    const MissionInputSnapshot& previous_input,
    const MissionInputSnapshot& current_input,
    const MissionSnapshot& previous_snapshot,
    planner::MissionPlanner& planner) const {
    ReplanResult res{};
    if (replay_mode_) {
        res.replay_locked = true;
        res.replan_triggered = false;
        res.decision.decision_id = 1U;
        res.decision.confidence_score = 1.0;
        res.decision.evidence_list.push_back("replay_mode=true");
        res.decision.reason_codes.push_back(MissionReason{
            "REPLAN_LOCKED_REPLAY_MODE",
            "ReplayMode active: dynamic replanning locked",
            "dynamic_replanning"});
        res.decision.decision_timestamp = current_input.timestamp;
        res.decision.decision_version = current_input.bsm_version;
        res.decision.decision_source = "DynamicReplanningEngine";
        return res;
    }

    res.triggers = detect_triggers(previous_input, current_input, previous_snapshot);
    if (res.triggers.empty()) {
        res.replan_triggered = false;
        res.decision.decision_id = 1U;
        res.decision.confidence_score = 0.98;
        res.decision.evidence_list.push_back("triggers_detected=0");
        res.decision.reason_codes.push_back(MissionReason{
            "NO_REPLAN_REQUIRED",
            "World state delta within tolerance; existing mission plan retained",
            "dynamic_replanning"});
        res.decision.decision_timestamp = current_input.timestamp;
        res.decision.decision_version = current_input.bsm_version;
        res.decision.decision_source = "DynamicReplanningEngine";
        return res;
    }

    // Incremental fast-path for localized room-hazard triggers (FireSpread / ExplosionOrCollapse /
    // SensorConfidenceChange) when victim/responder rosters did not change.
    bool room_only_triggers = !previous_snapshot.mission_list.empty() &&
                              previous_input.victims.size() == current_input.victims.size();
    std::unordered_set<std::uint64_t> affected_rooms;
    for (const auto& t : res.triggers) {
        if (t.kind == ReplanTriggerKind::FireSpread ||
            t.kind == ReplanTriggerKind::ExplosionOrCollapse ||
            t.kind == ReplanTriggerKind::SensorConfidenceChange) {
            affected_rooms.insert(t.entity_id);
        } else {
            room_only_triggers = false;
            break;
        }
    }

    if (room_only_triggers && !affected_rooms.empty()) {
        std::unordered_map<std::uint64_t, const sensors::RoomHazardAssessment*> cur_hazards;
        cur_hazards.reserve(current_input.hazard_assessments.size());
        for (const auto& h : current_input.hazard_assessments) {
            cur_hazards[h.room_id.value()] = &h;
        }

        auto snap = std::make_shared<MissionSnapshot>(previous_snapshot);
        snap->timestamp = current_input.timestamp;
        snap->simulation_tick = current_input.simulation_tick;
        ++snap->versions.mission_version;
        ++snap->versions.snapshot_version;

        for (auto& m : snap->mission_list) {
            if (affected_rooms.find(m.objective.target_room_id.value()) == affected_rooms.end()) {
                continue;
            }
            if (const auto hit = cur_hazards.find(m.objective.target_room_id.value());
                hit != cur_hazards.end()) {
                const auto* h = hit->second;
                m.risk.exposure_risk = h->hazard_score;
                m.risk.collapse_risk = h->collapse_risk;
                m.risk.thermal_risk = h->heat_score;
                m.risk.composite_risk = h->hazard_score;
                if (!h->tenable || h->hazard_score >= 0.80) {
                    m.priority = MissionPriority::Critical;
                } else if (h->hazard_score >= 0.60) {
                    m.priority = MissionPriority::High;
                }
                ++m.version;
                m.metadata.updated_at = current_input.timestamp;
            }
        }

        res.replan_triggered = true;
        res.diffs = compute_diffs(previous_snapshot, *snap, res.triggers);
        res.validation_report = MissionValidator::validate_graph(snap->graph);
        res.updated_snapshot = std::move(snap);
    } else {
        const planner::MissionPlanOutput planned = planner.plan(current_input);
        res.replan_triggered = true;
        res.updated_snapshot = planned.snapshot;
        res.validation_report = planned.validation_report;
        if (planned.snapshot != nullptr) {
            res.diffs = compute_diffs(previous_snapshot, *planned.snapshot, res.triggers);
        }
    }

    res.decision.decision_id = 1U;
    res.decision.confidence_score = 0.93;
    res.decision.evidence_list.push_back(
        "triggers=" + std::to_string(res.triggers.size()) +
        ";diffs=" + std::to_string(res.diffs.size()));
    for (const auto& t : res.triggers) {
        res.decision.reason_codes.push_back(MissionReason{
            std::string("REPLAN_") + to_string(t.kind),
            t.detail,
            "dynamic_replanning"});
    }
    res.decision.decision_timestamp = current_input.timestamp;
    res.decision.decision_version = current_input.bsm_version;
    res.decision.decision_source = "DynamicReplanningEngine";
    return res;
}

} // namespace firevision::mission::replanning
