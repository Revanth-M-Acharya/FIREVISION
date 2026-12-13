#include "firevision/mission/verification/mission_verifier.hpp"

#include "firevision/mission/domain/mission_codec.hpp"
#include "firevision/mission/lifecycle/mission_lifecycle_manager.hpp"
#include "firevision/mission/planner/mission_planner.hpp"
#include "firevision/mission/recommendations/command_recommendation_engine.hpp"
#include "firevision/mission/timeline/mission_timeline_recorder.hpp"
#include "firevision/mission/verification/mission_benchmark.hpp"

namespace firevision::mission::verification {

MissionVerificationReport MissionVerifier::run_all() {
    MissionVerificationReport rep{};

    MissionBenchmarkConfig small_cfg{};
    small_cfg.occupant_count = 30U;
    small_cfg.responder_count = 12U;
    small_cfg.max_missions = 50U;
    small_cfg.room_count = 10U;
    const MissionInputSnapshot input = MissionBenchmarkRunner::build_synthetic_input(small_cfg);

    // 1. Determinism check
    planner::MissionPlanner p1{};
    planner::MissionPlanner p2{};
    const auto out1 = p1.plan(input);
    const auto out2 = p2.plan(input);
    if (out1.snapshot != nullptr && out2.snapshot != nullptr &&
        out1.validation_report.valid && out2.validation_report.valid &&
        *out1.snapshot == *out2.snapshot) {
        rep.determinism_passed = true;
    } else {
        rep.failures.push_back("Determinism check failed");
    }

    // 2. DAG acyclicity check (valid graph passes + synthetic cycle fails)
    MissionGraph cyclic{};
    cyclic.nodes = {MissionID{1U}, MissionID{2U}};
    cyclic.edges = {
        MissionDependency{MissionID{1U}, MissionID{2U}, MissionDependencyKind::Requires, "a"},
        MissionDependency{MissionID{2U}, MissionID{1U}, MissionDependencyKind::Requires, "b"},
    };
    if (out1.snapshot != nullptr &&
        MissionValidator::validate_graph(out1.snapshot->graph).valid &&
        !MissionValidator::validate_graph(cyclic).valid) {
        rep.dag_acyclic_passed = true;
    } else {
        rep.failures.push_back("DAG acyclicity check failed");
    }

    // 3. Lifecycle FSM check
    lifecycle::MissionLifecycleManager fsm{};
    MissionState m{};
    m.mission_id = MissionID{1U};
    m.status = MissionStatus::Created;
    const auto t0 = time::Timestamp(1'000'000'000ULL, time::ClockDomain::Steady);
    const auto t1 = time::Timestamp(2'000'000'000ULL, time::ClockDomain::Steady);
    if (fsm.register_mission(m, t0, 1U) &&
        !fsm.transition(MissionID{1U}, MissionStatus::Completed, t1, 2U, "invalid").accepted &&
        fsm.transition(MissionID{1U}, MissionStatus::Assigned, t1, 2U, "assigned").accepted &&
        fsm.transition(MissionID{1U}, MissionStatus::Executing, t1, 2U, "exec").accepted &&
        fsm.transition(MissionID{1U}, MissionStatus::Completed, t1, 2U, "done").accepted) {
        rep.lifecycle_fsm_passed = true;
    } else {
        rep.failures.push_back("Lifecycle FSM check failed");
    }

    // 4. Advisory-only recommendation check
    if (out1.snapshot != nullptr) {
        recommendations::CommandRecommendationEngine rec_engine{};
        const auto rec_rep = rec_engine.recommend(input, *out1.snapshot);
        bool all_advisory = rec_rep.validation_report.valid;
        for (const auto& r : rec_rep.recommendations) {
            if (!r.command.advisory_only) {
                all_advisory = false;
                break;
            }
        }
        rep.advisory_only_passed = all_advisory;
    }
    if (!rep.advisory_only_passed) {
        rep.failures.push_back("Advisory-only check failed");
    }

    // 5. FVMR record + read-only replay roundtrip check
    if (out1.snapshot != nullptr) {
        timeline::MissionTimelineRecorder rec{16U, "verifier-rec"};
        if (rec.record_snapshot(out1.snapshot)) {
            const auto fvmr = rec.serialize_fvmr();
            timeline::MissionReplayPlayer player{};
            if (player.load_from_fvmr(fvmr) && player.is_replay_mode() &&
                player.current_snapshot() != nullptr &&
                player.current_snapshot()->versions == out1.snapshot->versions &&
                player.current_snapshot()->simulation_tick == out1.snapshot->simulation_tick &&
                player.current_snapshot()->graph == out1.snapshot->graph &&
                player.current_snapshot()->mission_list.size() ==
                    out1.snapshot->mission_list.size() &&
                player.current_snapshot()->assignments.size() ==
                    out1.snapshot->assignments.size() &&
                player.current_snapshot()->statistics == out1.snapshot->statistics) {
                rep.replay_roundtrip_passed = true;
            }
        }
    }
    if (!rep.replay_roundtrip_passed) {
        rep.failures.push_back("Replay roundtrip check failed");
    }

    return rep;
}

} // namespace firevision::mission::verification
