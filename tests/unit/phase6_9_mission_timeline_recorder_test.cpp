#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "firevision/mission/mission.hpp"

using namespace firevision;
using namespace firevision::mission;
using namespace firevision::mission::timeline;

namespace {

[[nodiscard]] std::shared_ptr<const MissionSnapshot> make_snapshot(
    std::uint64_t tick,
    std::uint64_t version) {
    auto s = std::make_shared<MissionSnapshot>();
    s->simulation_tick = tick;
    s->versions.mission_version = version;
    s->versions.snapshot_version = version;
    s->timestamp = time::Timestamp(tick * 1'000'000'000ULL, time::ClockDomain::Steady);

    MissionState m{};
    m.mission_id = MissionID{version};
    m.kind = MissionKind::Rescue;
    m.priority = MissionPriority::Critical;
    m.status = MissionStatus::Executing;
    m.objective.title = "Rescue tick " + std::to_string(tick);
    m.decision.decision_id = version;
    m.decision.confidence_score = 0.95;
    m.decision.evidence_list = {"sensor=ok"};
    m.decision.reason_codes = {MissionReason{"R1", "Valid reason", "planner"}};
    m.decision.decision_timestamp = s->timestamp;
    m.decision.decision_version = version;
    s->mission_list.push_back(m);
    s->graph.nodes.push_back(m.mission_id);
    s->decision_evidence.push_back(m.decision);
    return s;
}

void test_fvmr_roundtrip_tamper_and_replay() {
    MissionTimelineRecorder rec{16U, "recorder-01"};
    assert(!rec.is_replay_mode());

    for (std::uint64_t i = 1U; i <= 3U; ++i) {
        MissionTimelineEntry e{};
        e.sequence_number = i;
        e.event_kind = MissionEventKind::ExecutionUpdate;
        e.mission_id = MissionID{i};
        e.from_status = MissionStatus::Assigned;
        e.to_status = MissionStatus::Executing;
        e.timestamp = time::Timestamp(i * 1'000'000'000ULL, time::ClockDomain::Steady);
        e.simulation_tick = i * 10U;
        e.reason = "Tick update";
        assert(rec.record_snapshot(make_snapshot(i * 10U, i), {e}));
    }

    const MissionRecorderMetadata meta = rec.metadata();
    assert(meta.entry_count == 3U);
    assert(meta.append_only);
    assert(!rec.serialize_json().empty());

    // ReplayMode lockout on recorder
    rec.set_replay_mode(true);
    assert(rec.is_replay_mode());
    assert(!rec.record_snapshot(make_snapshot(40U, 4U)));
    MissionTimelineEntry blocked_entry{};
    blocked_entry.sequence_number = 4U;
    assert(!rec.record_entry(blocked_entry));

    const std::vector<std::uint8_t> fvmr = rec.serialize_fvmr();
    assert(!fvmr.empty());

    // Tamper detection
    std::vector<std::uint8_t> tampered = fvmr;
    tampered[tampered.size() / 2U] ^= 0xFFU;
    MissionRecorderMetadata bad_meta{};
    std::vector<MissionJournalFrame> bad_frames;
    std::string err;
    assert(!MissionTimelineRecorder::deserialize_fvmr(tampered, bad_meta, bad_frames, &err));
    assert(!err.empty());

    // Valid load into Read-Only MissionReplayPlayer
    MissionReplayPlayer player{};
    assert(player.is_replay_mode());
    assert(player.load_from_fvmr(fvmr, &err));
    assert(player.frame_count() == 3U);
    assert(player.current_snapshot()->simulation_tick == 10U);

    assert(player.step_forward()->simulation_tick == 20U);
    assert(player.step_forward()->simulation_tick == 30U);
    assert(player.step_backward()->simulation_tick == 20U);
    assert(player.seek_tick(25U)->simulation_tick == 20U);
    assert(player.seek_tick(100U)->simulation_tick == 30U);

    const MissionReplayMetadata rm = player.replay_metadata();
    assert(rm.replay_mode_read_only);
    assert(rm.integrity_verified);
    assert(rm.total_recorded_ticks == 3U);
    assert(rm.replay_tick == 30U);
}

void test_bounded_retention_and_thread_safety() {
    MissionTimelineRecorder rec{4U, "bounded"};
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&rec, t]() {
            for (int k = 1; k <= 5; ++k) {
                const auto tick = static_cast<std::uint64_t>(t * 10 + k);
                assert(rec.record_snapshot(make_snapshot(tick, tick)));
                (void)rec;
                (void)tick;
                (void)&make_snapshot;
            }
        });
    }
    for (auto& th : threads) {
        th.join();
    }
    assert(rec.frames().size() == 4U);
}

} // namespace

int main() {
    test_fvmr_roundtrip_tamper_and_replay();
    test_bounded_retention_and_thread_safety();
    std::cout << "phase6_9_mission_timeline_recorder_test: ALL PASSED\n";
    return 0;
}
