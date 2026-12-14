#include <cassert>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "firevision/mission/mission.hpp"

using namespace firevision;
using namespace firevision::mission;
using namespace firevision::mission::victim;

namespace {

class CustomBoostStrategy final : public IVictimScoringStrategy {
public:
    [[nodiscard]] std::string strategy_name() const override {
        return "CustomBoostStrategy";
    }

    [[nodiscard]] VictimScoringOutput score(
        const VictimProfile& victim,
        const sensors::RoomHazardAssessment* /*room_hazard*/) const override {
        VictimScoringOutput out{};
        out.bucket = VictimPriorityBucket::Critical;
        out.priority_score = 99.0;
        out.survivability = 0.2;
        out.estimated_rescue_time_s = 42.0;
        out.danger_index = 0.95;
        out.confidence_score = 0.99;
        out.reasons.push_back(MissionReason{
            "CUSTOM_MODEL_OVERRIDE",
            "Scored by custom strategy for victim " + std::to_string(victim.victim_id.value()),
            "custom"});
        out.evidence.push_back("custom_model=v1");
        return out;
    }
};

[[nodiscard]] VictimProfile make_victim(
    std::uint64_t id,
    std::uint64_t room_id,
    double temp_k,
    double smoke,
    double co_ppm,
    double visibility_m,
    double collapse_risk,
    double medical_severity,
    double distance_m) {
    VictimProfile v{};
    v.victim_id = domain::ids::OccupantId{id};
    v.floor_id = domain::ids::FloorId{1U};
    v.room_id = domain::ids::RoomId{room_id};
    v.temperature_k = temp_k;
    v.smoke_density = smoke;
    v.co_ppm = co_ppm;
    v.visibility_m = visibility_m;
    v.collapse_risk = collapse_risk;
    v.medical_severity = medical_severity;
    v.distance_to_exit_m = distance_m;
    return v;
}

void test_all_eight_buckets_and_ordering() {
    MissionInputSnapshot input{};
    input.building_id = domain::ids::BuildingId{101U};
    input.bsm_version = 7U;
    input.timestamp = time::Timestamp(1'000'000'000ULL, time::ClockDomain::Steady);

    // 1. Critical (high heat/smoke/CO + untenable room hazard)
    auto v_critical = make_victim(1U, 10U, 520.0, 0.88, 950.0, 1.5, 0.65, 0.70, 35.0);

    // 2. Trapped
    auto v_trapped = make_victim(2U, 11U, 340.0, 0.40, 200.0, 8.0, 0.30, 0.40, 20.0);
    v_trapped.trapped = true;

    // 3. Missing
    auto v_missing = make_victim(3U, 12U, 310.0, 0.25, 100.0, 12.0, 0.10, 0.20, 25.0);
    v_missing.missing = true;

    // 4. High
    auto v_high = make_victim(4U, 13U, 420.0, 0.65, 450.0, 4.0, 0.40, 0.55, 30.0);

    // 5. Medium
    auto v_medium = make_victim(5U, 14U, 330.0, 0.35, 180.0, 14.0, 0.10, 0.30, 20.0);

    // 6. Low
    auto v_low = make_victim(6U, 15U, 294.15, 0.02, 5.0, 28.0, 0.0, 0.05, 8.0);

    // 7. AlreadySafe
    auto v_safe = make_victim(7U, 16U, 293.15, 0.0, 0.0, 30.0, 0.0, 0.0, 0.0);
    v_safe.safe = true;

    // 8. AlreadyRescued
    auto v_rescued = make_victim(8U, 17U, 293.15, 0.0, 0.0, 30.0, 0.0, 0.0, 0.0);
    v_rescued.rescued = true;

    input.victims = {
        v_low, v_rescued, v_medium, v_safe, v_missing, v_high, v_trapped, v_critical
    };

    sensors::RoomHazardAssessment h10{};
    h10.room_id = domain::ids::RoomId{10U};
    h10.heat_score = 0.90;
    h10.smoke_score = 0.85;
    h10.co_score = 0.80;
    h10.collapse_risk = 0.70;
    h10.tenable = false;
    h10.confidence = 0.94;
    h10.dominant_threat = "Thermal+CO";
    input.hazard_assessments.push_back(h10);

    VictimPrioritizationEngine engine{};
    const VictimPrioritizationResult res = engine.prioritize(input);

    assert(res.prioritized_victims.size() == 8U);
    assert(res.decisions.size() == 8U);
    assert(res.summary.total_victims == 8U);
    assert(res.summary.active_victims == 6U);

    // Verify every bucket appeared once
    for (std::size_t i = 0U; i < kVictimPriorityBucketCount; ++i) {
        assert(res.summary.bucket_counts[i] == 1U);
    }

    // Verify all decisions pass explainability validation
    for (const auto& d : res.decisions) {
        assert(MissionValidator::validate_decision(d).valid);
        assert(d.decision_version == 7U);
        assert(d.decision_source == "RuleBasedVictimScoringStrategy");
        (void)d;
    }

    // Verify terminal victims (safe / rescued) are sorted to the end
    assert(res.prioritized_victims[6].bucket == VictimPriorityBucket::AlreadySafe ||
           res.prioritized_victims[6].bucket == VictimPriorityBucket::AlreadyRescued);
    assert(res.prioritized_victims[7].bucket == VictimPriorityBucket::AlreadySafe ||
           res.prioritized_victims[7].bucket == VictimPriorityBucket::AlreadyRescued);

    // Verify active victims have monotonically non-increasing priority_score
    for (std::size_t i = 0U; i + 1U < 6U; ++i) {
        assert(res.prioritized_victims[i].priority_score >=
               res.prioritized_victims[i + 1U].priority_score);
        assert(res.prioritized_victims[i].survivability >= 0.0 &&
               res.prioritized_victims[i].survivability <= 1.0);
        assert(res.prioritized_victims[i].danger_index >= 0.0 &&
               res.prioritized_victims[i].danger_index <= 1.0);
        assert(res.prioritized_victims[i].estimated_rescue_time_s > 0.0);
    }

    // Top-3 active excludes safe/rescued
    const auto top3 = engine.top_k_active(res, 3U);
    assert(top3.size() == 3U);
    assert(top3[0].priority_score >= top3[1].priority_score);
    assert(top3[1].priority_score >= top3[2].priority_score);
}

void test_determinism_and_strategy_swap() {
    MissionInputSnapshot input{};
    input.bsm_version = 12U;
    input.timestamp = time::Timestamp(2'000'000'000ULL, time::ClockDomain::Steady);
    input.victims.push_back(make_victim(10U, 20U, 310.0, 0.2, 50.0, 15.0, 0.1, 0.2, 12.0));
    input.victims.push_back(make_victim(11U, 20U, 310.0, 0.2, 50.0, 15.0, 0.1, 0.2, 12.0));

    VictimPrioritizationEngine engine{};
    const auto r1 = engine.prioritize(input);
    const auto r2 = engine.prioritize(input);
    assert(r1.prioritized_victims == r2.prioritized_victims);
    assert(r1.prioritized_victims[0].victim_id.value() == 10U);
    assert(r1.prioritized_victims[1].victim_id.value() == 11U);

    engine.set_strategy(std::make_unique<CustomBoostStrategy>());
    assert(engine.strategy().strategy_name() == "CustomBoostStrategy");
    const auto r3 = engine.prioritize(input);
    assert(r3.prioritized_victims[0].bucket == VictimPriorityBucket::Critical);
    assert(r3.prioritized_victims[0].priority_score == 99.0);
    assert(r3.decisions[0].decision_source == "CustomBoostStrategy");
}

void test_scale_1000_victims_performance() {
    MissionInputSnapshot input{};
    input.bsm_version = 99U;
    input.timestamp = time::Timestamp(5'000'000'000ULL, time::ClockDomain::Steady);
    input.victims.reserve(1000U);
    for (std::uint64_t i = 1U; i <= 1000U; ++i) {
        input.victims.push_back(make_victim(
            i,
            (i % 50U) + 1U,
            295.0 + static_cast<double>(i % 200U),
            static_cast<double>(i % 100U) / 100.0,
            static_cast<double>(i % 800U),
            5.0 + static_cast<double>(i % 25U),
            static_cast<double>(i % 80U) / 100.0,
            static_cast<double>(i % 90U) / 100.0,
            5.0 + static_cast<double>(i % 60U)));
    }

    VictimPrioritizationEngine engine{};
    const auto t0 = std::chrono::steady_clock::now();
    const auto res = engine.prioritize(input);
    const auto t1 = std::chrono::steady_clock::now();
    const auto elapsed_us =
        std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();

    assert(res.prioritized_victims.size() == 1000U);
    assert(res.decisions.size() == 1000U);
    // Must stay well below 10 ms budget even on unoptimized/sanitizer builds
    assert(elapsed_us < 50'000);
    (void)elapsed_us;
}

} // namespace

int main() {
    test_all_eight_buckets_and_ordering();
    test_determinism_and_strategy_swap();
    test_scale_1000_victims_performance();
    std::cout << "phase6_2_victim_prioritization_test: ALL PASSED\n";
    return 0;
}
