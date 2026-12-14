#include <cassert>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "firevision/mission/mission.hpp"

using namespace firevision;
using namespace firevision::mission;
using namespace firevision::mission::assignment;

namespace {

class FixedCustomAssignmentStrategy final : public IFirefighterAssignmentStrategy {
public:
    [[nodiscard]] std::string strategy_name() const override {
        return "FixedCustomAssignmentStrategy";
    }

    [[nodiscard]] AssignmentCandidateScore evaluate_candidate(
        const ResponderProfile& responder,
        const MissionState& /*mission*/,
        const geometry::Point3D& /*target_position*/,
        double /*estimated_route_cost_s*/,
        const std::vector<sensors::RoomHazardAssessment>& /*hazards*/) const override {
        AssignmentCandidateScore s{};
        s.responder_id = responder.responder_id;
        s.eligible = responder.available;
        s.suitability_score = 88.0;
        s.estimated_scba_margin_s = responder.scba_remaining_s;
        s.workload_score = 0.2;
        s.confidence_score = 0.95;
        s.reasons.push_back(MissionReason{"CUSTOM_ASSIGN", "Custom strategy candidate", "assignment"});
        s.evidence.push_back("custom_strategy=true");
        return s;
    }
};

[[nodiscard]] ResponderProfile make_responder(
    std::uint64_t id,
    const std::string& callsign,
    double x,
    double scba_bar,
    double scba_s,
    bool rit_capable = true) {
    ResponderProfile r{};
    r.responder_id = domain::ids::FirefighterId{id};
    r.callsign = callsign;
    r.floor_id = domain::ids::FloorId{1U};
    r.room_id = domain::ids::RoomId{1U};
    r.position = geometry::Point3D{x, 0.0, 0.0};
    r.scba_pressure_bar = scba_bar;
    r.scba_remaining_s = scba_s;
    r.rit_capable = rit_capable;
    return r;
}

[[nodiscard]] MissionState make_mission(
    std::uint64_t id,
    bool req_backup = true,
    bool req_rit = true,
    bool req_tic = false,
    bool req_forcible = false) {
    MissionState m{};
    m.mission_id = MissionID{id};
    m.kind = MissionKind::Rescue;
    m.priority = MissionPriority::High;
    m.objective.target_room_id = domain::ids::RoomId{10U};
    m.objective.target_duration_s = 180.0;
    m.constraints.min_scba_margin_s = 300.0;
    m.constraints.requires_backup = req_backup;
    m.constraints.requires_rit = req_rit;
    m.constraints.require_thermal_imager = req_tic;
    m.constraints.require_forcible_entry = req_forcible;
    return m;
}

void test_primary_backup_rit_and_rejections() {
    auto r1 = make_responder(1U, "E1-A", 5.0, 290.0, 1800.0, true);
    auto r2 = make_responder(2U, "E1-B", 8.0, 285.0, 1750.0, false);
    auto r3 = make_responder(3U, "RIT-1", 15.0, 295.0, 1900.0, true);

    // Ineligible responders: low SCBA, biometric alert, overloaded, missing thermal imager
    auto r_low_scba = make_responder(4U, "LOW-AIR", 1.0, 60.0, 200.0, true);
    auto r_biometric = make_responder(5U, "MED-ALERT", 1.0, 290.0, 1800.0, true);
    r_biometric.biometric_health = sensors::FirefighterBiometricHealth::MedicalAlert;
    auto r_overloaded = make_responder(6U, "OVERLOAD", 1.0, 290.0, 1800.0, true);
    r_overloaded.active_mission_count = 2U;
    auto r_no_tic = make_responder(7U, "NO-TIC", 1.0, 290.0, 1800.0, true);
    r_no_tic.thermal_imager_ok = false;

    const std::vector<ResponderProfile> responders{
        r_low_scba, r_biometric, r_overloaded, r_no_tic, r2, r3, r1
    };

    AssignmentRequest req{};
    req.mission = make_mission(101U, true, true, true, false);
    req.target_position = geometry::Point3D{6.0, 0.0, 0.0};
    req.estimated_route_cost_s = 60.0;

    FirefighterAssignmentEngine engine{};
    const auto ts = time::Timestamp(1'000'000'000ULL, time::ClockDomain::Steady);
    const AssignmentOutcome out = engine.assign_mission(req, responders, {}, ts, 3U, 42U);

    assert(out.assigned);
    assert(out.assignment.assignment_id == 42U);
    assert(out.assignment.mission_id == MissionID{101U});
    assert(out.assignment.backup_firefighter_ids.size() == 1U);
    assert(out.assignment.primary_firefighter_id != out.assignment.backup_firefighter_ids[0]);
    assert(out.assignment.rit_firefighter_id != out.assignment.primary_firefighter_id);
    assert(out.assignment.rit_firefighter_id != out.assignment.backup_firefighter_ids[0]);
    assert(out.assignment.primary_firefighter_id.value() != 4U);
    assert(out.assignment.primary_firefighter_id.value() != 5U);
    assert(out.assignment.primary_firefighter_id.value() != 6U);
    assert(out.assignment.primary_firefighter_id.value() != 7U);
    assert(MissionValidator::validate_decision(out.decision).valid);

    // If only 1 responder is eligible, backup+RIT requirement must fail cleanly with explainable decision
    const AssignmentOutcome fail_out = engine.assign_mission(req, {r1}, {}, ts, 3U, 43U);
    assert(!fail_out.assigned);
    assert(!fail_out.failure_reason.empty());
    assert(MissionValidator::validate_decision(fail_out.decision).valid);
}

void test_workload_balancing_and_strategy_swap() {
    std::vector<ResponderProfile> responders;
    for (std::uint64_t i = 1U; i <= 6U; ++i) {
        responders.push_back(make_responder(i, "FF-" + std::to_string(i), 10.0, 290.0, 1800.0, true));
    }

    std::vector<AssignmentRequest> requests;
    for (std::uint64_t m = 1U; m <= 4U; ++m) {
        AssignmentRequest req{};
        req.mission = make_mission(m, true, false, false, false);
        req.target_position = geometry::Point3D{12.0, 0.0, 0.0};
        req.estimated_route_cost_s = 30.0;
        requests.push_back(req);
    }

    FirefighterAssignmentEngine engine{};
    const auto ts = time::Timestamp(2'000'000'000ULL, time::ClockDomain::Steady);
    const AssignmentBatchResult batch = engine.assign_batch(requests, responders, {}, ts, 5U);

    assert(batch.assigned_count == 4U);
    assert(batch.unassigned_count == 0U);
    assert(batch.assignments.size() == 4U);
    assert(batch.decisions.size() == 4U);
    // Primary responders should spread across distinct firefighters rather than overloading one
    assert(batch.assignments[0].primary_firefighter_id !=
           batch.assignments[1].primary_firefighter_id);

    engine.set_strategy(std::make_unique<FixedCustomAssignmentStrategy>());
    assert(engine.strategy().strategy_name() == "FixedCustomAssignmentStrategy");
    const auto custom = engine.assign_mission(requests[0], responders, {}, ts, 6U, 99U);
    assert(custom.assigned);
    assert(custom.decision.decision_source == "FixedCustomAssignmentStrategy");
}

void test_scale_100_responders_50_missions() {
    std::vector<ResponderProfile> responders;
    responders.reserve(100U);
    for (std::uint64_t i = 1U; i <= 100U; ++i) {
        responders.push_back(make_responder(
            i,
            "FF-" + std::to_string(i),
            static_cast<double>(i),
            290.0,
            1800.0,
            true));
    }

    std::vector<AssignmentRequest> requests;
    requests.reserve(50U);
    for (std::uint64_t m = 1U; m <= 50U; ++m) {
        AssignmentRequest req{};
        req.mission = make_mission(m, true, true, false, false);
        req.target_position = geometry::Point3D{static_cast<double>(m), 5.0, 0.0};
        req.estimated_route_cost_s = 45.0;
        requests.push_back(req);
    }

    FirefighterAssignmentEngine engine{};
    const auto ts = time::Timestamp(3'000'000'000ULL, time::ClockDomain::Steady);
    const auto t0 = std::chrono::steady_clock::now();
    const auto batch = engine.assign_batch(requests, responders, {}, ts, 10U);
    const auto t1 = std::chrono::steady_clock::now();
    const auto elapsed_us =
        std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

    assert(batch.assigned_count == 50U);
    assert(elapsed_us < 50'000);
    (void)elapsed_us;
}

} // namespace

int main() {
    test_primary_backup_rit_and_rejections();
    test_workload_balancing_and_strategy_swap();
    test_scale_100_responders_50_missions();
    std::cout << "phase6_3_firefighter_assignment_test: ALL PASSED\n";
    return 0;
}
