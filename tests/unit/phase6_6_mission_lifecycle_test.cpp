#include <cassert>
#include <iostream>
#include <thread>
#include <vector>

#include "firevision/mission/mission.hpp"

using namespace firevision;
using namespace firevision::mission;
using namespace firevision::mission::lifecycle;

namespace {

[[nodiscard]] MissionState make_mission(std::uint64_t id, std::uint64_t deadline_ns = 0ULL) {
    MissionState m{};
    m.mission_id = MissionID{id};
    m.kind = MissionKind::Rescue;
    m.priority = MissionPriority::High;
    m.status = MissionStatus::Created;
    if (deadline_ns > 0ULL) {
        m.constraints.deadline = time::Timestamp(deadline_ns, time::ClockDomain::Steady);
    }
    return m;
}

void test_fsm_transitions_and_rejections() {
    assert(!MissionLifecycleManager::is_valid_transition(MissionStatus::Created, MissionStatus::Completed));
    assert(!MissionLifecycleManager::is_valid_transition(MissionStatus::Created, MissionStatus::Created));
    assert(!MissionLifecycleManager::is_valid_transition(MissionStatus::Completed, MissionStatus::Executing));
    assert(MissionLifecycleManager::is_valid_transition(MissionStatus::Created, MissionStatus::Queued));
    assert(MissionLifecycleManager::is_valid_transition(MissionStatus::Executing, MissionStatus::Completed));

    MissionLifecycleManager mgr{};
    const auto t0 = time::Timestamp(1'000'000'000ULL, time::ClockDomain::Steady);
    const auto t1 = time::Timestamp(2'000'000'000ULL, time::ClockDomain::Steady);
    const auto t2 = time::Timestamp(3'000'000'000ULL, time::ClockDomain::Steady);
    const auto t3 = time::Timestamp(4'000'000'000ULL, time::ClockDomain::Steady);
    const auto t4 = time::Timestamp(5'000'000'000ULL, time::ClockDomain::Steady);
    const auto t5 = time::Timestamp(6'000'000'000ULL, time::ClockDomain::Steady);
    const auto t6 = time::Timestamp(7'000'000'000ULL, time::ClockDomain::Steady);
    const auto t7 = time::Timestamp(8'000'000'000ULL, time::ClockDomain::Steady);
    const auto t8 = time::Timestamp(9'000'000'000ULL, time::ClockDomain::Steady);

    assert(mgr.register_mission(make_mission(1U), t0, 1U));
    assert(!mgr.register_mission(make_mission(1U), t0, 1U)); // duplicate rejected
    (void)t0;
    (void)&make_mission;
    assert(mgr.active_count() == 1U);

    // Invalid jump Created -> Completed rejected
    const auto bad = mgr.transition(MissionID{1U}, MissionStatus::Completed, t1, 2U, "skip");
    assert(!bad.accepted);
    assert(MissionValidator::validate_decision(bad.decision).valid);

    // Valid full lifecycle across states
    assert(mgr.transition(MissionID{1U}, MissionStatus::Queued, t1, 2U, "queued").accepted);
    assert(mgr.transition(MissionID{1U}, MissionStatus::Assigned, t2, 3U, "assigned").accepted);
    assert(mgr.transition(MissionID{1U}, MissionStatus::Accepted, t3, 4U, "accepted").accepted);
    assert(mgr.transition(MissionID{1U}, MissionStatus::Executing, t4, 5U, "executing").accepted);

    // Non-monotonic timestamp rejected
    const auto non_mono = mgr.transition(MissionID{1U}, MissionStatus::Paused, t2, 6U, "backwards");
    assert(!non_mono.accepted);

    assert(mgr.transition(MissionID{1U}, MissionStatus::Paused, t5, 6U, "paused").accepted);
    assert(mgr.transition(MissionID{1U}, MissionStatus::Waiting, t5, 6U, "waiting").accepted);
    assert(mgr.transition(MissionID{1U}, MissionStatus::Blocked, t6, 7U, "blocked").accepted);
    assert(mgr.transition(MissionID{1U}, MissionStatus::Replanned, t7, 8U, "replanned").accepted);
    assert(mgr.transition(MissionID{1U}, MissionStatus::Executing, t7, 8U, "resumed").accepted);

    MissionProgress prog{};
    prog.completion_ratio = 0.75;
    prog.steps_completed = 3U;
    prog.steps_total = 4U;
    assert(mgr.update_progress(MissionID{1U}, prog, t7, 8U));
    (void)prog;

    assert(mgr.transition(MissionID{1U}, MissionStatus::Completed, t8, 9U, "rescued").accepted);
    assert(mgr.active_count() == 0U);

    // Terminal state cannot transition further
    assert(!mgr.transition(MissionID{1U}, MissionStatus::Cancelled, t8, 10U, "too late").accepted);
    (void)t3;
    (void)t4;
    (void)t5;
    (void)t6;
    (void)t7;
    (void)t8;

    const auto exec = mgr.execution_state(MissionID{1U});
    assert(exec.has_value());
    assert(exec->status == MissionStatus::Completed);
    assert(exec->retry_count == 1U);

    const auto hist = mgr.history(MissionID{1U});
    assert(hist.has_value());
    assert(hist->entries.size() == 11U); // 1 registration + 10 transitions
    assert(hist->checkpoints.size() == 1U);
}

void test_timeouts_and_replay_lockout() {
    MissionLifecycleManager mgr{};
    const auto t0 = time::Timestamp(1'000'000'000ULL, time::ClockDomain::Steady);
    assert(mgr.register_mission(make_mission(10U, 5'000'000'000ULL), t0, 1U));
    assert(mgr.register_mission(make_mission(11U, 10'000'000'000ULL), t0, 1U));

    const auto timed_out = mgr.check_timeouts(
        time::Timestamp(6'000'000'000ULL, time::ClockDomain::Steady),
        6U);
    assert(timed_out.size() == 1U);
    assert(timed_out[0].mission_id == MissionID{10U});
    assert(timed_out[0].to_status == MissionStatus::TimedOut);
    assert(mgr.active_count() == 1U);

    // Strict ReplayMode lockout
    mgr.set_replay_mode(true);
    assert(mgr.is_replay_mode());
    assert(!mgr.register_mission(make_mission(12U), t0, 7U));
    (void)t0;
    const auto locked = mgr.transition(
        MissionID{11U},
        MissionStatus::Cancelled,
        time::Timestamp(7'000'000'000ULL, time::ClockDomain::Steady),
        7U,
        "attempt during replay");
    assert(!locked.accepted);
    assert(mgr.check_timeouts(
        time::Timestamp(20'000'000'000ULL, time::ClockDomain::Steady),
        8U).empty());

    mgr.set_replay_mode(false);
    assert(mgr.transition(
        MissionID{11U},
        MissionStatus::Cancelled,
        time::Timestamp(7'000'000'000ULL, time::ClockDomain::Steady),
        8U,
        "cancelled after replay").accepted);
}

void test_concurrent_thread_safety() {
    MissionLifecycleManager mgr{};
    const auto t0 = time::Timestamp(1'000'000'000ULL, time::ClockDomain::Steady);
    for (std::uint64_t i = 1U; i <= 16U; ++i) {
        assert(mgr.register_mission(make_mission(i), t0, 1U));
    }
    (void)t0;

    std::vector<std::thread> threads;
    for (std::uint64_t w = 0U; w < 4U; ++w) {
        threads.emplace_back([&mgr, w]() {
            (void)mgr;
            const auto t1 = time::Timestamp(2'000'000'000ULL, time::ClockDomain::Steady);
            const auto t2 = time::Timestamp(3'000'000'000ULL, time::ClockDomain::Steady);
            (void)t1;
            (void)t2;
            for (std::uint64_t k = 1U; k <= 4U; ++k) {
                const MissionID mid{(w * 4U) + k};
                assert(mgr.transition(mid, MissionStatus::Assigned, t1, 2U, "assign").accepted);
                assert(mgr.transition(mid, MissionStatus::Executing, t1, 2U, "exec").accepted);
                assert(mgr.transition(mid, MissionStatus::Completed, t2, 3U, "done").accepted);
            }
        });
    }
    for (auto& th : threads) {
        th.join();
    }
    assert(mgr.active_count() == 0U);
    assert(mgr.total_count() == 16U);
}

} // namespace

int main() {
    test_fsm_transitions_and_rejections();
    test_timeouts_and_replay_lockout();
    test_concurrent_thread_safety();
    std::cout << "phase6_6_mission_lifecycle_test: ALL PASSED\n";
    return 0;
}
