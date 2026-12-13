#include <cassert>
#include <cstdlib>
#include <iostream>

#include "firevision/mission/mission.hpp"

using namespace firevision::mission::verification;

int main() {
    const MissionVerificationReport vrep = MissionVerifier::run_all();
    assert(vrep.determinism_passed);
    assert(vrep.dag_acyclic_passed);
    assert(vrep.lifecycle_fsm_passed);
    assert(vrep.advisory_only_passed);
    assert(vrep.replay_roundtrip_passed);
    assert(vrep.all_passed());

    const MissionBenchmarkReport brep = MissionBenchmarkRunner::run();
    assert(brep.victims_processed == 1000U);
    assert(brep.responders_evaluated == 100U);
    assert(brep.missions_generated == 500U);
    assert(brep.recommendations_generated > 0U);

    std::cout << "MissionBenchmark(1000/100/500): gen_ms=" << brep.mission_generation_ms
              << " replan_ms=" << brep.mission_replan_ms
              << " rec_ms=" << brep.recommendation_generation_ms
              << " within_budgets=" << (brep.within_release_budgets ? "true" : "false")
              << "\n";

#if defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#define FIREVISION_SANITIZER_ACTIVE 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define FIREVISION_SANITIZER_ACTIVE 1
#endif

#if defined(__OPTIMIZE__) && !defined(FIREVISION_SANITIZER_ACTIVE)
    // Under -O2 release builds without sanitizers or MallocStackLogging, verify hard
    // Phase 6.10 budgets: generation < 10 ms, replan < 5 ms, recommendation < 3 ms
    if (std::getenv("MallocStackLogging") == nullptr) {
        assert(brep.within_release_budgets);
    }
#endif

    std::cout << "phase6_10_mission_verification_test: ALL PASSED\n";
    return 0;
}
