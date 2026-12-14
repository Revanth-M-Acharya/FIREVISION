#include "firevision/digital_twin/blackbox/blackbox_recorder.hpp"
#include "firevision/digital_twin/blackbox/replay_controller.hpp"
#include "firevision/digital_twin/blackbox/replay_player.hpp"
#include "firevision/digital_twin/rendering/building_renderer.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <thread>
#include <vector>

namespace {

using namespace firevision;
using namespace firevision::digital_twin;

void test_blackbox_recording_tamper_detection_and_file_roundtrip() {
    BlackboxRecorderConfig cfg;
    cfg.max_memory_frames = 128U;
    cfg.keyframe_interval = 5U;
    BlackboxRecorder recorder(cfg, "bb-rec-test");
    recorder.start_recording(1U, 1000000000ULL);
    assert(recorder.is_recording());

    BuildingRenderer renderer;
    BuildingGeometryInput geo;
    geo.building_id = 1U;
    geo.building_name = "Test Tower";
    geo.map_revision = 1U;
    geo.floors.push_back({1U, 0U, 0.0, 3.2, "F1", {{0.0, 0.0}, {10.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}}});
    renderer.load_building(geo);

    for (std::uint64_t i = 0U; i < 15U; ++i) {
        renderer.update_sync_metadata(i + 1U, false, {});
        auto snap_ptr = renderer.render_frame(0.016);
        assert(snap_ptr != nullptr);
        RenderSnapshot copy_snap = *snap_ptr;
        copy_snap.generated_at =
            time::Timestamp{(i + 1U) * 1000000000ULL, time::ClockDomain::System};
        assert(recorder.record_frame(copy_snap, "Frame " + std::to_string(i + 1U)).ok());
    }
    const std::uint64_t bm_id =
        recorder.add_bookmark(7000000000ULL, "Flashover Onset", "Critical");
    assert(bm_id == 1U);
    (void)bm_id;

    assert(recorder.record_count() == 15U);
    assert(recorder.keyframe_count() == 3U); // Indices 0, 5, 10
    assert(recorder.bookmark_count() == 1U);
    assert(recorder.verify_integrity());

    // Tamper check: flip 1 byte inside exported FVBB stream
    std::vector<std::uint8_t> raw = recorder.export_journal();
    assert(BlackboxRecorder::import_journal(raw).ok());
    std::vector<std::uint8_t> tampered = raw;
    tampered[tampered.size() / 2U] ^= 0xFFU;
    assert(!BlackboxRecorder::import_journal(tampered).ok());

    // Save/load disk roundtrip
    const std::string path = "/tmp/fv_phase4_9_test_journal.fvbb";
    assert(recorder.save_to_file(path).ok());
    const auto loaded = BlackboxRecorder::load_from_file(path);
    std::remove(path.c_str());
    assert(loaded.ok());
    assert(loaded.value().records.size() == 15U);
    assert(loaded.value().bookmarks.size() == 1U);
    assert(loaded.value().verify_chain_integrity());
}

void test_replay_seek_step_reverse_and_read_only_isolation() {
    static_assert(ReplayPlayer::is_read_only());
    static_assert(ReplayController::is_read_only());

    BlackboxRecorderConfig cfg;
    cfg.keyframe_interval = 4U;
    BlackboxRecorder rec(cfg, "bb-replay-src");
    rec.start_recording(7U, 1000000000ULL);

    for (std::uint64_t i = 0U; i < 12U; ++i) {
        RenderSnapshot s;
        s.building_id = 7U;
        s.bsm_version = 100U + i;
        s.generated_at = time::Timestamp{(i + 1U) * 1000000000ULL, time::ClockDomain::System};
        assert(rec.record_frame(s, "Step #" + std::to_string(i)).ok());
    }
    const std::uint64_t bm_id = rec.add_bookmark(9000000000ULL, "Crew Entry", "Mission");

    ReplayPlayer player;
    assert(player.load_from_bytes(rec.export_journal()).ok());
    assert(player.is_loaded());
    assert(player.record_count() == 12U);
    assert(player.keyframe_count() == 3U); // 0, 4, 8
    assert(player.find_nearest_keyframe_index(9000000000ULL) == 8U);

    DashboardModel dash("bb-dash");
    ReplayController ctrl(player, &dash);

    // Seek to 6s -> bit-exact bsm_version 105
    const auto s6 = ctrl.seek(6000000000ULL);
    assert(s6.ok());
    assert(s6.value().snapshot.has_value());
    assert(s6.value().snapshot->bsm_version == 105U);
    assert(dash.is_read_only());

    // Command safety guard must block dispatches while Replay/BlackBox is active
    OperatorCommandIntent cmd;
    cmd.intent_id = 42U;
    cmd.operator_id = "ic-01";
    cmd.action_kind = "Dispatch";
    cmd.reason = "Test";
    cmd.operator_confirmed = true;
    const auto r_blocked = dash.request_operator_command(cmd);
    assert(!r_blocked.accepted);
    assert(r_blocked.blocked_read_only);

    // Step forward/backward
    const auto fwd = ctrl.step_forward();
    assert(fwd.ok() && fwd.value().snapshot->bsm_version == 106U);
    const auto bwd = ctrl.step_backward();
    assert(bwd.ok() && bwd.value().snapshot->bsm_version == 105U);

    // Bookmark jump -> 9s -> bsm_version 108
    const auto jmp = ctrl.jump_to_bookmark(bm_id);
    assert(jmp.ok() && jmp.value().snapshot->bsm_version == 108U);

    // Fast-forward 2.0x tick(1.0s) -> 11s
    assert(ctrl.play(2.0).ok());
    assert(ctrl.state() == ReplayPlaybackState::FastForward);
    const auto ff_res = ctrl.tick(1.0);
    assert(ff_res.ok() && ctrl.current_timestamp_ns() == 11000000000ULL);

    // Reverse -2.0x tick(2.0s) -> 7s
    ctrl.set_rate(-2.0);
    assert(ctrl.state() == ReplayPlaybackState::Reverse);
    const auto rev_res = ctrl.tick(2.0);
    assert(rev_res.ok() && ctrl.current_timestamp_ns() == 7000000000ULL);
    ctrl.pause();
    assert(ctrl.state() == ReplayPlaybackState::Paused);

    // Concurrent seek & read safety check for TSan
    std::thread seeker([&]() {
        for (std::uint64_t t = 1U; t <= 12U; ++t) {
            assert(ctrl.seek(t * 1000000000ULL).ok());
        }
    });
    std::thread inspector([&]() {
        for (int k = 0; k < 20; ++k) {
            (void)ctrl.current_snapshot();
            (void)ctrl.current_timestamp_ns();
        }
    });
    seeker.join();
    inspector.join();
}

} // namespace

int main() {
    test_blackbox_recording_tamper_detection_and_file_roundtrip();
    test_replay_seek_step_reverse_and_read_only_isolation();
    std::cout << "phase4_9_blackbox_replay_test: ALL PASSED\n";
    return 0;
}
