#include "firevision/mission/mission.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <vector>

namespace {

using namespace firevision;
using namespace firevision::mission;

MissionDecision make_valid_decision(std::uint64_t id) {
    MissionDecision d{};
    d.decision_id = id;
    d.confidence_score = 0.92;
    d.evidence_list = {"SmokeSensor:101 > 0.45", "VictimPriority:Critical"};
    d.supporting_sensors = {101U, 102U};
    d.supporting_hazards = {501U};
    d.reason_codes = {MissionReason{"R-RESCUE-01", "Trapped occupant in smoke compartment", "Rescue"}};
    d.decision_timestamp = time::Timestamp(1'000'000'000ULL, time::ClockDomain::Steady);
    d.decision_version = 1U;
    d.decision_source = "rule-based-planner-v1";
    return d;
}

void test_all_32_domain_types_and_validators() {
    assert(kMissionStatusCount == 13U);
    assert(kMissionKindCount == 9U);
    assert(kVictimPriorityBucketCount == 8U);
    assert(kCommandRecommendationKindCount == 11U);
    assert(is_terminal_status(MissionStatus::Completed));
    assert(is_terminal_status(MissionStatus::TimedOut));
    assert(!is_terminal_status(MissionStatus::Executing));

    MissionState m1{};
    m1.mission_id = MissionID(1U);
    m1.parent_mission_id = MissionID(0U);
    m1.child_mission_ids = {MissionID(2U)};
    m1.kind = MissionKind::Rescue;
    m1.priority = MissionPriority::ImmediateLifeSafety;
    m1.status = MissionStatus::Assigned;
    m1.objective.title = "Extract occupant room 101";
    m1.objective.target_floor_id = domain::ids::FloorId(1U);
    m1.objective.target_room_id = domain::ids::RoomId(101U);
    m1.decision = make_valid_decision(1U);
    m1.version = 1U;

    MissionState m2 = m1;
    m2.mission_id = MissionID(2U);
    m2.parent_mission_id = MissionID(1U);
    m2.child_mission_ids.clear();
    m2.kind = MissionKind::Suppression;
    m2.objective.title = "Suppress corridor fire";
    m2.dependencies.push_back(
        MissionDependency{MissionID(1U), MissionID(2U), MissionDependencyKind::Follows, "Clear rescue first"});

    MissionGraph dag{};
    dag.graph_version = 1U;
    dag.nodes = {MissionID(1U), MissionID(2U)};
    dag.edges = {MissionDependency{MissionID(1U), MissionID(2U), MissionDependencyKind::Requires, "Sequential"}};
    assert(MissionValidator::validate_graph(dag).valid);

    // Cycle detection rejects circular graph
    MissionGraph cyclic = dag;
    cyclic.edges.push_back(MissionDependency{MissionID(2U), MissionID(1U), MissionDependencyKind::Blocks, "Cycle"});
    assert(!MissionValidator::validate_graph(cyclic).valid);

    // Self-dependency rejected
    MissionGraph self_loop{};
    self_loop.nodes = {MissionID(5U)};
    self_loop.edges = {MissionDependency{MissionID(5U), MissionID(5U), MissionDependencyKind::Requires, "Self"}};
    assert(!MissionValidator::validate_graph(self_loop).valid);

    // Explainability & advisory enforcement
    MissionDecision bad_dec{};
    bad_dec.confidence_score = 1.5;
    assert(!MissionValidator::validate_decision(bad_dec).valid);

    MissionRecommendation rec{};
    rec.recommendation_id = 10U;
    rec.kind = CommandRecommendationKind::EvacuateFloor;
    rec.command.command_id = 10U;
    rec.command.kind = CommandRecommendationKind::EvacuateFloor;
    rec.command.target_floor_id = domain::ids::FloorId(2U);
    rec.command.advisory_only = true;
    rec.reason = "Floor 2 smoke threshold exceeded";
    rec.confidence = 0.89;
    rec.evidence_list = {"Room 201 smoke=0.62"};
    rec.reason_codes = {MissionReason{"R-EVAC-02", "Smoke spread upward", "Evacuation"}};
    assert(MissionValidator::validate_recommendation(rec).valid);

    MissionRecommendation bad_rec = rec;
    bad_rec.command.advisory_only = false;
    assert(!MissionValidator::validate_recommendation(bad_rec).valid);

    // Exercise remaining domain structs cleanly
    VictimProfile vp{};
    vp.victim_id = domain::ids::OccupantId(301U);
    vp.bucket = VictimPriorityBucket::Critical;
    ResponderProfile rp{};
    rp.responder_id = domain::ids::FirefighterId(401U);
    MissionZone mz{};
    mz.zone_id = domain::ids::ZoneId(10U);
    MissionCheckpoint mcp{};
    mcp.mission_id = m1.mission_id;
    MissionResult mres{};
    mres.mission_id = m1.mission_id;
    MissionOutcome mout{m1.mission_id, mres, m1.score, "Nominal"};
    MissionPlannerState pstate{1U, MissionVersionSet{}, 2U, 0U, true};
    MissionExecutionState estate{m1.mission_id, MissionStatus::Executing, {}, {}, 0U, ""};
    MissionEvent mev{1U, m1.mission_id, MissionEventKind::MissionCreation, MissionPriority::High, {}, "planner", "Created"};
    MissionHistory mhist{};
    mhist.entries.push_back(MissionTimelineEntry{1U, MissionEventKind::MissionCreation, m1.mission_id, MissionStatus::Created, MissionStatus::Assigned, {}, 1U, "Init", "planner"});
    mhist.checkpoints.push_back(mcp);
    MissionRecorderMetadata rmeta{};
    MissionInputSnapshot in_snap{};
    in_snap.victims.push_back(vp);
    in_snap.responders.push_back(rp);
    in_snap.zones.push_back(mz);
    assert(mout.mission_id == m1.mission_id && pstate.initialized &&
           estate.status == MissionStatus::Executing && mev.event_id == 1U &&
           mhist.entries.size() == 1U && rmeta.append_only && !in_snap.victims.empty());
    (void)pstate;
}

void test_immutable_snapshot_fvmn_codec_and_tamper() {
    MissionSnapshot snap{};
    snap.versions = {3U, 2U, 4U, 3U, 1U, 5U};
    snap.timestamp = time::Timestamp(2'500'000'000ULL, time::ClockDomain::Steady);
    snap.simulation_tick = 25U;
    snap.environment_tag = simulation::kSimulatedEnvironmentTag;
    snap.average_confidence = 0.94;
    snap.replay_metadata = {false, "trace-01", 25U, 100U, 1.0, true};

    MissionState m1{};
    m1.mission_id = MissionID(1U);
    m1.kind = MissionKind::Rescue;
    m1.priority = MissionPriority::Critical;
    m1.status = MissionStatus::Executing;
    m1.objective.title = "Rescue patient room 202";
    m1.objective.target_floor_id = domain::ids::FloorId(2U);
    m1.objective.target_room_id = domain::ids::RoomId(202U);
    m1.decision = make_valid_decision(11U);
    m1.metadata.decision_source = "rule-based-planner-v1";
    m1.metadata.environment_tag = simulation::kSimulatedEnvironmentTag;
    snap.mission_list.push_back(m1);

    snap.graph.graph_version = 2U;
    snap.graph.nodes = {MissionID(1U)};

    MissionAssignment asg{};
    asg.assignment_id = 71U;
    asg.mission_id = MissionID(1U);
    asg.primary_firefighter_id = domain::ids::FirefighterId(10001U);
    asg.rit_firefighter_id = domain::ids::FirefighterId(10002U);
    asg.team_callsign = "ENGINE-1";
    asg.assignment_version = 2U;
    asg.estimated_scba_margin_s = 900.0;
    asg.rationale = "Nearest thermal-equipped team with >15m SCBA margin";
    snap.assignments.push_back(asg);

    MissionRecommendation rec{};
    rec.recommendation_id = 81U;
    rec.kind = CommandRecommendationKind::RequestMedical;
    rec.command.command_id = 81U;
    rec.command.kind = CommandRecommendationKind::RequestMedical;
    rec.command.target_floor_id = domain::ids::FloorId(2U);
    rec.command.target_room_id = domain::ids::RoomId(202U);
    rec.command.advisory_only = true;
    rec.reason = "Patient collapsed inside room 202";
    rec.confidence = 0.95;
    rec.evidence_list = {"VictimProfile:301 collapsed=true"};
    rec.reason_codes = {MissionReason{"R-MED-01", "Patient immobilization", "Medical"}};
    snap.recommendation_list.push_back(rec);

    snap.statistics.total_missions = 1U;
    snap.statistics.active_missions = 1U;
    snap.statistics.average_confidence = 0.94;

    assert(MissionValidator::validate_snapshot(snap).valid);

    const std::vector<std::uint8_t> bin = MissionCodec::serialize_binary(snap);
    const auto dec = MissionCodec::deserialize_binary(bin);
    assert(dec.ok());
    assert(dec.value() == snap);

    std::vector<std::uint8_t> tampered = bin;
    tampered[tampered.size() / 2U] ^= 0x3CU;
    assert(!MissionCodec::deserialize_binary(tampered).ok());

    const std::string json_str = MissionCodec::to_json(snap);
    assert(json_str.find("\"snapshot_version\":5") != std::string::npos);

    const std::string path = "/tmp/fv_phase6_1_snapshot.fvmn";
    assert(MissionCodec::save_binary_file(snap, path).ok());
    const auto loaded = MissionCodec::load_binary_file(path);
    std::remove(path.c_str());
    assert(loaded.ok());
    assert(loaded.value() == snap);
}

} // namespace

int main() {
    test_all_32_domain_types_and_validators();
    test_immutable_snapshot_fvmn_codec_and_tamper();
    std::cout << "phase6_1_mission_domain_test: ALL PASSED\n";
    return 0;
}
