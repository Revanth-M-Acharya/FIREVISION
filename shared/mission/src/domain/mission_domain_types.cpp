#include "firevision/mission/domain/mission_domain_types.hpp"

#include <cmath>

namespace firevision::mission {

namespace {

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& item : src) {
        dst.push_back(item);
    }
}

[[nodiscard]] bool approx_eq(double a, double b) noexcept {
    if (std::isnan(a) || std::isnan(b)) {
        return false;
    }
    return std::fabs(a - b) <= 1e-9;
}

[[nodiscard]] bool pt_eq(const geometry::Point3D& a, const geometry::Point3D& b) noexcept {
    return approx_eq(a.x, b.x) && approx_eq(a.y, b.y) && approx_eq(a.z, b.z);
}

} // namespace

bool MissionVersionSet::operator==(const MissionVersionSet& other) const noexcept {
    return mission_version == other.mission_version &&
           assignment_version == other.assignment_version &&
           route_version == other.route_version &&
           decision_version == other.decision_version &&
           recommendation_version == other.recommendation_version &&
           snapshot_version == other.snapshot_version;
}

bool MissionObjective::operator==(const MissionObjective& other) const noexcept {
    return title == other.title &&
           description == other.description &&
           target_floor_id == other.target_floor_id &&
           target_room_id == other.target_room_id &&
           target_zone_id == other.target_zone_id &&
           target_exit_id == other.target_exit_id &&
           target_victim_id == other.target_victim_id &&
           approx_eq(target_duration_s, other.target_duration_s);
}

MissionAssignment::MissionAssignment(const MissionAssignment& other)
    : assignment_id(other.assignment_id),
      mission_id(other.mission_id),
      primary_firefighter_id(other.primary_firefighter_id),
      rit_firefighter_id(other.rit_firefighter_id),
      team_callsign(other.team_callsign),
      assignment_version(other.assignment_version),
      workload_score(other.workload_score),
      estimated_scba_margin_s(other.estimated_scba_margin_s),
      rationale(other.rationale) {
    copy_vec(backup_firefighter_ids, other.backup_firefighter_ids);
}

MissionAssignment& MissionAssignment::operator=(const MissionAssignment& other) {
    if (this == &other) {
        return *this;
    }
    assignment_id = other.assignment_id;
    mission_id = other.mission_id;
    primary_firefighter_id = other.primary_firefighter_id;
    copy_vec(backup_firefighter_ids, other.backup_firefighter_ids);
    rit_firefighter_id = other.rit_firefighter_id;
    team_callsign = other.team_callsign;
    assignment_version = other.assignment_version;
    workload_score = other.workload_score;
    estimated_scba_margin_s = other.estimated_scba_margin_s;
    rationale = other.rationale;
    return *this;
}

bool MissionAssignment::operator==(const MissionAssignment& other) const noexcept {
    return assignment_id == other.assignment_id &&
           mission_id == other.mission_id &&
           primary_firefighter_id == other.primary_firefighter_id &&
           backup_firefighter_ids == other.backup_firefighter_ids &&
           rit_firefighter_id == other.rit_firefighter_id &&
           team_callsign == other.team_callsign &&
           assignment_version == other.assignment_version &&
           approx_eq(workload_score, other.workload_score) &&
           approx_eq(estimated_scba_margin_s, other.estimated_scba_margin_s) &&
           rationale == other.rationale;
}

bool MissionResult::operator==(const MissionResult& other) const noexcept {
    return mission_id == other.mission_id &&
           terminal_status == other.terminal_status &&
           completed_at == other.completed_at &&
           approx_eq(actual_duration_s, other.actual_duration_s) &&
           victims_rescued == other.victims_rescued &&
           success == other.success &&
           summary == other.summary;
}

bool MissionMetadata::operator==(const MissionMetadata& other) const noexcept {
    return schema_version.major == other.schema_version.major &&
           schema_version.minor == other.schema_version.minor &&
           schema_version.patch == other.schema_version.patch &&
           created_at == other.created_at &&
           updated_at == other.updated_at &&
           creation_tick == other.creation_tick &&
           decision_source == other.decision_source &&
           environment_tag == other.environment_tag &&
           replay_mode == other.replay_mode;
}

bool VictimProfile::operator==(const VictimProfile& other) const noexcept {
    return victim_id == other.victim_id &&
           role == other.role &&
           floor_id == other.floor_id &&
           room_id == other.room_id &&
           pt_eq(position, other.position) &&
           bucket == other.bucket &&
           approx_eq(priority_score, other.priority_score) &&
           approx_eq(survivability, other.survivability) &&
           approx_eq(estimated_rescue_time_s, other.estimated_rescue_time_s) &&
           approx_eq(danger_index, other.danger_index) &&
           approx_eq(medical_severity, other.medical_severity) &&
           approx_eq(smoke_density, other.smoke_density) &&
           approx_eq(temperature_k, other.temperature_k) &&
           approx_eq(co_ppm, other.co_ppm) &&
           approx_eq(visibility_m, other.visibility_m) &&
           approx_eq(collapse_risk, other.collapse_risk) &&
           approx_eq(distance_to_exit_m, other.distance_to_exit_m) &&
           accessible == other.accessible &&
           trapped == other.trapped &&
           collapsed == other.collapsed &&
           rescued == other.rescued &&
           safe == other.safe &&
           missing == other.missing;
}

bool ResponderProfile::operator==(const ResponderProfile& other) const noexcept {
    return responder_id == other.responder_id &&
           callsign == other.callsign &&
           floor_id == other.floor_id &&
           room_id == other.room_id &&
           pt_eq(position, other.position) &&
           approx_eq(scba_pressure_bar, other.scba_pressure_bar) &&
           approx_eq(scba_remaining_s, other.scba_remaining_s) &&
           biometric_health == other.biometric_health &&
           approx_eq(heart_rate_bpm, other.heart_rate_bpm) &&
           approx_eq(core_temperature_c, other.core_temperature_c) &&
           current_status == other.current_status &&
           scba_unit_ok == other.scba_unit_ok &&
           pass_armed == other.pass_armed &&
           thermal_imager_ok == other.thermal_imager_ok &&
           forcible_entry_tool == other.forcible_entry_tool &&
           rit_capable == other.rit_capable &&
           available == other.available &&
           active_mission_count == other.active_mission_count;
}

MissionZone::MissionZone(const MissionZone& other)
    : zone_id(other.zone_id),
      floor_id(other.floor_id),
      hazard_score(other.hazard_score),
      evacuation_urgency(other.evacuation_urgency),
      tenable(other.tenable),
      isolated(other.isolated) {
    copy_vec(room_ids, other.room_ids);
}

MissionZone& MissionZone::operator=(const MissionZone& other) {
    if (this == &other) {
        return *this;
    }
    zone_id = other.zone_id;
    floor_id = other.floor_id;
    copy_vec(room_ids, other.room_ids);
    hazard_score = other.hazard_score;
    evacuation_urgency = other.evacuation_urgency;
    tenable = other.tenable;
    isolated = other.isolated;
    return *this;
}

bool MissionZone::operator==(const MissionZone& other) const noexcept {
    return zone_id == other.zone_id &&
           floor_id == other.floor_id &&
           room_ids == other.room_ids &&
           approx_eq(hazard_score, other.hazard_score) &&
           approx_eq(evacuation_urgency, other.evacuation_urgency) &&
           tenable == other.tenable &&
           isolated == other.isolated;
}

bool MissionCheckpoint::operator==(const MissionCheckpoint& other) const noexcept {
    return checkpoint_id == other.checkpoint_id &&
           mission_id == other.mission_id &&
           label == other.label &&
           tick_index == other.tick_index &&
           timestamp == other.timestamp &&
           approx_eq(progress_ratio, other.progress_ratio) &&
           status == other.status;
}

bool MissionProgress::operator==(const MissionProgress& other) const noexcept {
    return approx_eq(completion_ratio, other.completion_ratio) &&
           approx_eq(elapsed_s, other.elapsed_s) &&
           approx_eq(remaining_estimate_s, other.remaining_estimate_s) &&
           steps_completed == other.steps_completed &&
           steps_total == other.steps_total;
}

bool MissionStatistics::operator==(const MissionStatistics& other) const noexcept {
    return total_missions == other.total_missions &&
           active_missions == other.active_missions &&
           completed_missions == other.completed_missions &&
           failed_missions == other.failed_missions &&
           blocked_missions == other.blocked_missions &&
           replanned_missions == other.replanned_missions &&
           critical_victims == other.critical_victims &&
           assigned_responders == other.assigned_responders &&
           approx_eq(average_confidence, other.average_confidence) &&
           approx_eq(last_update_duration_us, other.last_update_duration_us);
}

MissionConstraints::MissionConstraints(const MissionConstraints& other)
    : deadline(other.deadline),
      max_exposure_risk(other.max_exposure_risk),
      min_scba_margin_s(other.min_scba_margin_s),
      requires_backup(other.requires_backup),
      requires_rit(other.requires_rit),
      require_thermal_imager(other.require_thermal_imager),
      require_forcible_entry(other.require_forcible_entry) {
    copy_vec(blocked_room_ids, other.blocked_room_ids);
}

MissionConstraints& MissionConstraints::operator=(const MissionConstraints& other) {
    if (this == &other) {
        return *this;
    }
    deadline = other.deadline;
    max_exposure_risk = other.max_exposure_risk;
    min_scba_margin_s = other.min_scba_margin_s;
    requires_backup = other.requires_backup;
    requires_rit = other.requires_rit;
    require_thermal_imager = other.require_thermal_imager;
    require_forcible_entry = other.require_forcible_entry;
    copy_vec(blocked_room_ids, other.blocked_room_ids);
    return *this;
}

bool MissionConstraints::operator==(const MissionConstraints& other) const noexcept {
    return deadline == other.deadline &&
           approx_eq(max_exposure_risk, other.max_exposure_risk) &&
           approx_eq(min_scba_margin_s, other.min_scba_margin_s) &&
           requires_backup == other.requires_backup &&
           requires_rit == other.requires_rit &&
           require_thermal_imager == other.require_thermal_imager &&
           require_forcible_entry == other.require_forcible_entry &&
           blocked_room_ids == other.blocked_room_ids;
}

bool MissionScore::operator==(const MissionScore& other) const noexcept {
    return approx_eq(overall_score, other.overall_score) &&
           approx_eq(urgency_score, other.urgency_score) &&
           approx_eq(feasibility_score, other.feasibility_score) &&
           approx_eq(safety_margin_score, other.safety_margin_score) &&
           approx_eq(confidence, other.confidence);
}

bool MissionRisk::operator==(const MissionRisk& other) const noexcept {
    return approx_eq(exposure_risk, other.exposure_risk) &&
           approx_eq(collapse_risk, other.collapse_risk) &&
           approx_eq(thermal_risk, other.thermal_risk) &&
           approx_eq(smoke_toxicity_risk, other.smoke_toxicity_risk) &&
           approx_eq(scba_depletion_risk, other.scba_depletion_risk) &&
           approx_eq(composite_risk, other.composite_risk);
}

bool MissionReason::operator==(const MissionReason& other) const noexcept {
    return reason_code == other.reason_code &&
           summary == other.summary &&
           category == other.category;
}

MissionDecision::MissionDecision(const MissionDecision& other)
    : decision_id(other.decision_id),
      confidence_score(other.confidence_score),
      decision_timestamp(other.decision_timestamp),
      decision_version(other.decision_version),
      decision_source(other.decision_source) {
    copy_vec(evidence_list, other.evidence_list);
    copy_vec(supporting_sensors, other.supporting_sensors);
    copy_vec(supporting_hazards, other.supporting_hazards);
    copy_vec(reason_codes, other.reason_codes);
}

MissionDecision& MissionDecision::operator=(const MissionDecision& other) {
    if (this == &other) {
        return *this;
    }
    decision_id = other.decision_id;
    confidence_score = other.confidence_score;
    copy_vec(evidence_list, other.evidence_list);
    copy_vec(supporting_sensors, other.supporting_sensors);
    copy_vec(supporting_hazards, other.supporting_hazards);
    copy_vec(reason_codes, other.reason_codes);
    decision_timestamp = other.decision_timestamp;
    decision_version = other.decision_version;
    decision_source = other.decision_source;
    return *this;
}

bool MissionDecision::operator==(const MissionDecision& other) const noexcept {
    return decision_id == other.decision_id &&
           approx_eq(confidence_score, other.confidence_score) &&
           evidence_list == other.evidence_list &&
           supporting_sensors == other.supporting_sensors &&
           supporting_hazards == other.supporting_hazards &&
           reason_codes == other.reason_codes &&
           decision_timestamp == other.decision_timestamp &&
           decision_version == other.decision_version &&
           decision_source == other.decision_source;
}

bool MissionDependency::operator==(const MissionDependency& other) const noexcept {
    return from_mission_id == other.from_mission_id &&
           to_mission_id == other.to_mission_id &&
           kind == other.kind &&
           rationale == other.rationale;
}

MissionState::MissionState(const MissionState& other)
    : mission_id(other.mission_id),
      parent_mission_id(other.parent_mission_id),
      kind(other.kind),
      priority(other.priority),
      status(other.status),
      objective(other.objective),
      constraints(other.constraints),
      progress(other.progress),
      risk(other.risk),
      score(other.score),
      decision(other.decision),
      metadata(other.metadata),
      version(other.version) {
    copy_vec(child_mission_ids, other.child_mission_ids);
    copy_vec(dependencies, other.dependencies);
}

MissionState& MissionState::operator=(const MissionState& other) {
    if (this == &other) {
        return *this;
    }
    mission_id = other.mission_id;
    parent_mission_id = other.parent_mission_id;
    copy_vec(child_mission_ids, other.child_mission_ids);
    copy_vec(dependencies, other.dependencies);
    kind = other.kind;
    priority = other.priority;
    status = other.status;
    objective = other.objective;
    constraints = other.constraints;
    progress = other.progress;
    risk = other.risk;
    score = other.score;
    decision = other.decision;
    metadata = other.metadata;
    version = other.version;
    return *this;
}

bool MissionState::operator==(const MissionState& other) const noexcept {
    return mission_id == other.mission_id &&
           parent_mission_id == other.parent_mission_id &&
           child_mission_ids == other.child_mission_ids &&
           dependencies == other.dependencies &&
           kind == other.kind &&
           priority == other.priority &&
           status == other.status &&
           objective == other.objective &&
           constraints == other.constraints &&
           progress == other.progress &&
           risk == other.risk &&
           score == other.score &&
           decision == other.decision &&
           metadata == other.metadata &&
           version == other.version;
}

bool MissionCommand::operator==(const MissionCommand& other) const noexcept {
    return command_id == other.command_id &&
           kind == other.kind &&
           target_floor_id == other.target_floor_id &&
           target_room_id == other.target_room_id &&
           target_zone_id == other.target_zone_id &&
           advisory_only == other.advisory_only &&
           reason == other.reason &&
           priority == other.priority &&
           approx_eq(confidence, other.confidence);
}

MissionRecommendation::MissionRecommendation(const MissionRecommendation& other)
    : recommendation_id(other.recommendation_id),
      kind(other.kind),
      command(other.command),
      reason(other.reason),
      confidence(other.confidence),
      priority(other.priority),
      risk(other.risk),
      recommendation_version(other.recommendation_version),
      issued_at(other.issued_at),
      ttl(other.ttl),
      acknowledged(other.acknowledged),
      advisory_disclaimer(other.advisory_disclaimer) {
    copy_vec(evidence_list, other.evidence_list);
    copy_vec(supporting_sensors, other.supporting_sensors);
    copy_vec(supporting_hazards, other.supporting_hazards);
    copy_vec(reason_codes, other.reason_codes);
}

MissionRecommendation& MissionRecommendation::operator=(const MissionRecommendation& other) {
    if (this == &other) {
        return *this;
    }
    recommendation_id = other.recommendation_id;
    kind = other.kind;
    command = other.command;
    reason = other.reason;
    confidence = other.confidence;
    copy_vec(evidence_list, other.evidence_list);
    copy_vec(supporting_sensors, other.supporting_sensors);
    copy_vec(supporting_hazards, other.supporting_hazards);
    copy_vec(reason_codes, other.reason_codes);
    priority = other.priority;
    risk = other.risk;
    recommendation_version = other.recommendation_version;
    issued_at = other.issued_at;
    ttl = other.ttl;
    acknowledged = other.acknowledged;
    advisory_disclaimer = other.advisory_disclaimer;
    return *this;
}

bool MissionRecommendation::operator==(const MissionRecommendation& other) const noexcept {
    return recommendation_id == other.recommendation_id &&
           kind == other.kind &&
           command == other.command &&
           reason == other.reason &&
           approx_eq(confidence, other.confidence) &&
           evidence_list == other.evidence_list &&
           supporting_sensors == other.supporting_sensors &&
           supporting_hazards == other.supporting_hazards &&
           reason_codes == other.reason_codes &&
           priority == other.priority &&
           risk == other.risk &&
           recommendation_version == other.recommendation_version &&
           issued_at == other.issued_at &&
           ttl == other.ttl &&
           acknowledged == other.acknowledged &&
           advisory_disclaimer == other.advisory_disclaimer;
}

bool MissionTimelineEntry::operator==(const MissionTimelineEntry& other) const noexcept {
    return sequence_number == other.sequence_number &&
           event_kind == other.event_kind &&
           mission_id == other.mission_id &&
           from_status == other.from_status &&
           to_status == other.to_status &&
           timestamp == other.timestamp &&
           simulation_tick == other.simulation_tick &&
           reason == other.reason &&
           actor == other.actor;
}

bool MissionEvent::operator==(const MissionEvent& other) const noexcept {
    return event_id == other.event_id &&
           mission_id == other.mission_id &&
           event_kind == other.event_kind &&
           priority == other.priority &&
           timestamp == other.timestamp &&
           source == other.source &&
           summary == other.summary;
}

bool MissionOutcome::operator==(const MissionOutcome& other) const noexcept {
    return mission_id == other.mission_id &&
           result == other.result &&
           final_score == other.final_score &&
           lessons_learned == other.lessons_learned;
}

MissionGraph::MissionGraph(const MissionGraph& other)
    : graph_version(other.graph_version) {
    copy_vec(nodes, other.nodes);
    copy_vec(edges, other.edges);
}

MissionGraph& MissionGraph::operator=(const MissionGraph& other) {
    if (this == &other) {
        return *this;
    }
    graph_version = other.graph_version;
    copy_vec(nodes, other.nodes);
    copy_vec(edges, other.edges);
    return *this;
}

bool MissionGraph::operator==(const MissionGraph& other) const noexcept {
    return graph_version == other.graph_version &&
           nodes == other.nodes &&
           edges == other.edges;
}

bool MissionPlannerState::operator==(const MissionPlannerState& other) const noexcept {
    return plan_version == other.plan_version &&
           versions == other.versions &&
           active_mission_count == other.active_mission_count &&
           replan_count == other.replan_count &&
           initialized == other.initialized;
}

bool MissionExecutionState::operator==(const MissionExecutionState& other) const noexcept {
    return mission_id == other.mission_id &&
           status == other.status &&
           started_at == other.started_at &&
           last_tick_at == other.last_tick_at &&
           retry_count == other.retry_count &&
           blocked_reason == other.blocked_reason;
}

MissionHistory::MissionHistory(const MissionHistory& other)
    : mission_id(other.mission_id) {
    copy_vec(entries, other.entries);
    copy_vec(checkpoints, other.checkpoints);
}

MissionHistory& MissionHistory::operator=(const MissionHistory& other) {
    if (this == &other) {
        return *this;
    }
    mission_id = other.mission_id;
    copy_vec(entries, other.entries);
    copy_vec(checkpoints, other.checkpoints);
    return *this;
}

bool MissionHistory::operator==(const MissionHistory& other) const noexcept {
    return mission_id == other.mission_id &&
           entries == other.entries &&
           checkpoints == other.checkpoints;
}

bool MissionRecorderMetadata::operator==(const MissionRecorderMetadata& other) const noexcept {
    return recorder_id == other.recorder_id &&
           contract_version.major == other.contract_version.major &&
           contract_version.minor == other.contract_version.minor &&
           contract_version.patch == other.contract_version.patch &&
           started_at == other.started_at &&
           entry_count == other.entry_count &&
           append_only == other.append_only &&
           last_checksum_fnv1a == other.last_checksum_fnv1a;
}

bool MissionReplayMetadata::operator==(const MissionReplayMetadata& other) const noexcept {
    return replay_mode_read_only == other.replay_mode_read_only &&
           source_trace_id == other.source_trace_id &&
           replay_tick == other.replay_tick &&
           total_recorded_ticks == other.total_recorded_ticks &&
           approx_eq(replay_rate, other.replay_rate) &&
           integrity_verified == other.integrity_verified;
}

MissionInputSnapshot::MissionInputSnapshot(const MissionInputSnapshot& other)
    : building_id(other.building_id),
      bsm_version(other.bsm_version),
      simulation_tick(other.simulation_tick),
      timestamp(other.timestamp),
      time_sync(other.time_sync),
      environment_tag(other.environment_tag) {
    copy_vec(graph_nodes, other.graph_nodes);
    copy_vec(graph_edges, other.graph_edges);
    copy_vec(hazard_assessments, other.hazard_assessments);
    copy_vec(victims, other.victims);
    copy_vec(responders, other.responders);
    copy_vec(zones, other.zones);
}

MissionInputSnapshot& MissionInputSnapshot::operator=(const MissionInputSnapshot& other) {
    if (this == &other) {
        return *this;
    }
    building_id = other.building_id;
    bsm_version = other.bsm_version;
    simulation_tick = other.simulation_tick;
    timestamp = other.timestamp;
    time_sync = other.time_sync;
    environment_tag = other.environment_tag;
    copy_vec(graph_nodes, other.graph_nodes);
    copy_vec(graph_edges, other.graph_edges);
    copy_vec(hazard_assessments, other.hazard_assessments);
    copy_vec(victims, other.victims);
    copy_vec(responders, other.responders);
    copy_vec(zones, other.zones);
    return *this;
}

MissionSnapshot::MissionSnapshot(const MissionSnapshot& other)
    : versions(other.versions),
      timestamp(other.timestamp),
      simulation_tick(other.simulation_tick),
      environment_tag(other.environment_tag),
      graph(other.graph),
      average_confidence(other.average_confidence),
      statistics(other.statistics),
      replay_metadata(other.replay_metadata) {
    copy_vec(mission_list, other.mission_list);
    copy_vec(assignments, other.assignments);
    copy_vec(victim_priorities, other.victim_priorities);
    copy_vec(route_plans, other.route_plans);
    copy_vec(recommendation_list, other.recommendation_list);
    copy_vec(decision_evidence, other.decision_evidence);
}

MissionSnapshot& MissionSnapshot::operator=(const MissionSnapshot& other) {
    if (this == &other) {
        return *this;
    }
    versions = other.versions;
    timestamp = other.timestamp;
    simulation_tick = other.simulation_tick;
    environment_tag = other.environment_tag;
    copy_vec(mission_list, other.mission_list);
    graph = other.graph;
    copy_vec(assignments, other.assignments);
    copy_vec(victim_priorities, other.victim_priorities);
    copy_vec(route_plans, other.route_plans);
    copy_vec(recommendation_list, other.recommendation_list);
    copy_vec(decision_evidence, other.decision_evidence);
    average_confidence = other.average_confidence;
    statistics = other.statistics;
    replay_metadata = other.replay_metadata;
    return *this;
}

bool MissionSnapshot::operator==(const MissionSnapshot& other) const noexcept {
    return versions == other.versions &&
           timestamp == other.timestamp &&
           simulation_tick == other.simulation_tick &&
           environment_tag == other.environment_tag &&
           mission_list == other.mission_list &&
           graph == other.graph &&
           assignments == other.assignments &&
           victim_priorities == other.victim_priorities &&
           route_plans == other.route_plans &&
           recommendation_list == other.recommendation_list &&
           decision_evidence == other.decision_evidence &&
           approx_eq(average_confidence, other.average_confidence) &&
           statistics == other.statistics &&
           replay_metadata == other.replay_metadata;
}

} // namespace firevision::mission
