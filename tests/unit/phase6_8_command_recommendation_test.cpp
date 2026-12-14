#include <cassert>
#include <chrono>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "firevision/mission/mission.hpp"

using namespace firevision;
using namespace firevision::mission;
using namespace firevision::mission::recommendations;

namespace {

class CustomRecommendationStrategy final : public IRecommendationStrategy {
public:
    [[nodiscard]] std::string strategy_name() const override {
        return "CustomRecommendationStrategy";
    }

    [[nodiscard]] std::vector<MissionRecommendation> generate(
        const RecommendationContext& context) const override {
        MissionRecommendation r{};
        r.recommendation_id = 1U;
        r.kind = CommandRecommendationKind::EvacuateFloor;
        r.command.command_id = 1U;
        r.command.kind = CommandRecommendationKind::EvacuateFloor;
        // Even if a custom plugin attempts to clear advisory_only, engine must enforce true
        r.command.advisory_only = false;
        r.command.reason = "Custom advisory evacuation";
        r.reason = r.command.reason;
        r.confidence = 0.99;
        r.evidence_list = {"custom_model=v1"};
        r.reason_codes = {MissionReason{"CUSTOM_REC", "Custom recommendation", "custom"}};
        r.priority = MissionPriority::ImmediateLifeSafety;
        r.issued_at = context.input.timestamp;
        return {r};
    }
};

void test_all_eleven_recommendation_kinds() {
    MissionInputSnapshot in{};
    in.bsm_version = 5U;
    in.timestamp = time::Timestamp(1'000'000'000ULL, time::ClockDomain::Steady);

    // 1. Responder in Mayday + low air + MedicalAlert -> ImmediateWithdrawal, RequestMedical
    ResponderProfile ff1{};
    ff1.responder_id = domain::ids::FirefighterId{1U};
    ff1.callsign = "E1-A";
    ff1.floor_id = domain::ids::FloorId{2U};
    ff1.room_id = domain::ids::RoomId{201U};
    ff1.scba_remaining_s = 180.0;
    ff1.current_status = sensors::FirefighterMissionStatus::EmergencyMayday;
    ff1.biometric_health = sensors::FirefighterBiometricHealth::MedicalAlert;
    in.responders.push_back(ff1);

    // 2. Hazards:
    // Room 201: untenable, high hazard, high collapse, high heat -> EvacuateFloor, CloseElevator, DelayEntry, AvoidCorridor
    sensors::RoomHazardAssessment h201{};
    h201.floor_id = domain::ids::FloorId{2U};
    h201.zone_id = domain::ids::ZoneId{20U};
    h201.room_id = domain::ids::RoomId{201U};
    h201.hazard_score = 0.88;
    h201.heat_score = 0.85;
    h201.smoke_score = 0.80;
    h201.collapse_risk = 0.82;
    h201.tenable = false;
    h201.confidence = 0.92;

    // Room 202: high smoke, moderate heat -> VentilateArea; low confidence -> SearchRoom
    sensors::RoomHazardAssessment h202{};
    h202.floor_id = domain::ids::FloorId{2U};
    h202.zone_id = domain::ids::ZoneId{20U};
    h202.room_id = domain::ids::RoomId{202U};
    h202.hazard_score = 0.45;
    h202.heat_score = 0.35;
    h202.smoke_score = 0.70;
    h202.confidence = 0.55;

    // Room 203 (stairwell): clean -> UseStaircase
    sensors::RoomHazardAssessment h203{};
    h203.floor_id = domain::ids::FloorId{2U};
    h203.room_id = domain::ids::RoomId{203U};
    h203.hazard_score = 0.10;
    h203.tenable = true;
    h203.confidence = 0.96;

    in.hazard_assessments = {h201, h202, h203};

    // 3. Zone -> SealZone
    MissionZone z{};
    z.zone_id = domain::ids::ZoneId{20U};
    z.floor_id = domain::ids::FloorId{2U};
    z.room_ids = {domain::ids::RoomId{201U}};
    z.hazard_score = 0.80;
    z.isolated = false;
    in.zones.push_back(z);

    // 4. Victims -> RequestMedical + SearchRoom
    VictimProfile v1{};
    v1.victim_id = domain::ids::OccupantId{10U};
    v1.floor_id = domain::ids::FloorId{2U};
    v1.room_id = domain::ids::RoomId{201U};
    v1.medical_severity = 0.80;
    v1.missing = true;
    in.victims.push_back(v1);

    // 5. Graph nodes -> AvoidCorridor + UseStaircase
    sensors::DecisionGraphNode corridor{};
    corridor.node_id = 10U;
    corridor.floor_id = domain::ids::FloorId{2U};
    corridor.room_id = domain::ids::RoomId{201U};
    corridor.kind = sensors::DecisionNodeKind::Corridor;

    sensors::DecisionGraphNode stair{};
    stair.node_id = 11U;
    stair.floor_id = domain::ids::FloorId{2U};
    stair.room_id = domain::ids::RoomId{203U};
    stair.kind = sensors::DecisionNodeKind::Stairwell;
    in.graph_nodes = {corridor, stair};

    // 6. Snapshot with a Queued mission -> DeployAdditionalCrew
    MissionSnapshot snap{};
    snap.versions.recommendation_version = 3U;
    MissionState qm{};
    qm.mission_id = MissionID{1U};
    qm.status = MissionStatus::Queued;
    snap.mission_list.push_back(qm);

    CommandRecommendationEngine engine{};
    const auto t0 = std::chrono::steady_clock::now();
    const RecommendationReport report = engine.recommend(in, snap);
    const auto t1 = std::chrono::steady_clock::now();
    const auto elapsed_us =
        std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

    assert(report.validation_report.valid);
    assert(report.recommendations.size() == report.decisions.size());
    assert(elapsed_us < 10'000);
    (void)elapsed_us;

    std::set<CommandRecommendationKind> kinds;
    for (const auto& rec : report.recommendations) {
        assert(rec.command.advisory_only);
        assert(MissionValidator::validate_recommendation(rec).valid);
        kinds.insert(rec.kind);
    }
    assert(kinds.size() == kCommandRecommendationKindCount);

    for (const auto& d : report.decisions) {
        assert(MissionValidator::validate_decision(d).valid);
        (void)d;
    }

    const auto top3 = engine.top_k(report, 3U);
    assert(top3.size() == 3U);
    assert(static_cast<int>(top3[0].priority) >= static_cast<int>(top3[1].priority));

    // Custom strategy swap + hard advisory_only enforcement
    engine.set_strategy(std::make_unique<CustomRecommendationStrategy>());
    assert(engine.strategy().strategy_name() == "CustomRecommendationStrategy");
    const RecommendationReport custom = engine.recommend(in, snap);
    assert(custom.validation_report.valid);
    assert(custom.recommendations.size() == 1U);
    assert(custom.recommendations[0].command.advisory_only);
}

} // namespace

int main() {
    test_all_eleven_recommendation_kinds();
    std::cout << "phase6_8_command_recommendation_test: ALL PASSED\n";
    return 0;
}
