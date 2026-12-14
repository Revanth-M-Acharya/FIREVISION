#include "firevision/core/ownership.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/simulation/simulation.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <thread>
#include <vector>

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::simulation::EmergencyTimelineEngine>);

namespace {

using namespace firevision;
using namespace firevision::simulation;

void test_lifecycle_playback_scaling_and_milestones() {
    TimelineConfig cfg{};
    cfg.default_step_dt_s = 1.0;
    cfg.time_scale = 1.0;
    cfg.auto_checkpoint_interval_s = 10.0;
    cfg.stop_on_scenario_outcome = false;

    EmergencyTimelineEngine tl("p56-life", cfg);
    events::EventBus bus(events::EventBusConfig{2048U, events::BackpressurePolicy::DropOldest});
    tl.attach_event_bus(&bus);

    assert(!tl.start().ok());
    assert(tl.initialize_preset(ScenarioPresetKind::KitchenFire, 42ULL).ok());
    assert(tl.playback_state() == TimelinePlaybackState::Ready);
    assert(tl.checkpoints().size() == 1U); // initial checkpoint

    assert(tl.start().ok());
    assert(tl.playback_state() == TimelinePlaybackState::Running);

    tl.pause();
    assert(tl.playback_state() == TimelinePlaybackState::Paused);
    assert(tl.resume().ok());
    assert(tl.playback_state() == TimelinePlaybackState::Running);

    assert(!tl.set_time_scale(200.0).ok());
    assert(tl.set_time_scale(2.0).ok()); // 2x acceleration
    assert(std::fabs(tl.time_scale() - 2.0) < 1e-9);

    const auto f1 = tl.step(1.0); // scaled dt == 2.0s
    assert(f1.ok());
    assert(std::fabs(f1.value().elapsed_s - 2.0) < 1e-9);
    assert(f1.value().tick_index == 1U);
    assert(f1.value().environment_tag == kSimulatedEnvironmentTag);
    assert(!f1.value().emitted_sensor_frames.empty());

    assert(tl.set_time_scale(1.0).ok());
    const auto f_run = tl.run_until(25.0, 2.5);
    assert(f_run.ok());
    assert(std::fabs(tl.elapsed_seconds() - 25.0) < 1e-6);
    assert(tl.checkpoints().size() >= 3U);

    bool any_milestone_triggered = false;
    for (const auto& m : tl.milestones()) {
        if (m.triggered) {
            any_milestone_triggered = true;
        }
    }
    assert(any_milestone_triggered);
    (void)any_milestone_triggered;
    assert(bus.dispatch_pending() > 0U);
}

void test_seek_checkpoints_runtime_injection_world_packet_and_fvtl_codec() {
    TimelineConfig cfg{};
    cfg.auto_checkpoint_interval_s = 15.0;
    cfg.stop_on_scenario_outcome = false;

    EmergencyTimelineEngine tl("p56-seek", cfg);
    assert(tl.initialize_preset(ScenarioPresetKind::HospitalEvacuation, 77ULL).ok());
    assert(tl.start().ok());

    const auto run30 = tl.run_until(30.0, 2.0);
    assert(run30.ok());
    const auto snap30 = tl.latest_world_packet();
    assert(snap30.environment_tag == kSimulatedEnvironmentTag);
    assert(!snap30.fire_rooms.empty());
    assert(!snap30.human_agents.empty());
    assert(snap30.facility.building_id == snap30.building_id);

    // Seek backward to 10.0s -> rewinds cleanly & produces exact deterministic state!
    assert(tl.seek_to(10.0, 2.0).ok());
    assert(std::fabs(tl.elapsed_seconds() - 10.0) < 1e-6);

    // Seek forward again to 30.0s -> matches initial 30s run!
    assert(tl.seek_to(30.0, 2.0).ok());
    const auto snap30_replayed = tl.latest_world_packet();
    assert(snap30_replayed.fire_rooms == snap30.fire_rooms);
    assert(snap30_replayed.human_agents == snap30.human_agents);

    // Runtime ad-hoc event injection + manual checkpoint
    InjectedEventSpec inj{};
    inj.event_id = 99999ULL;
    inj.kind = InjectedEventKind::WaterLeakage;
    inj.priority = SimulationEventPriority::High;
    inj.target_room_id = snap30.facility.rooms.front().room_id;
    inj.magnitude = 1.5;
    assert(tl.inject_runtime_event(inj).ok());

    const auto cp = tl.capture_checkpoint("after-water-injection");
    assert(cp.ok());
    assert(cp.value().label == "after-water-injection");

    // Binary FVTL trace codec + file persistence + tamper detection + JSON export
    const auto tr = tl.export_trace();
    assert(tr.environment_tag == kSimulatedEnvironmentTag);
    assert(!tr.milestones.empty());
    assert(!tr.checkpoints.empty());

    const auto bin = TimelineTraceCodec::serialize_binary(tr);
    const auto dec = TimelineTraceCodec::deserialize_binary(bin);
    assert(dec.ok());
    assert(dec.value() == tr);

    auto tampered = bin;
    tampered[tampered.size() / 2U] ^= 0x7EU;
    assert(!TimelineTraceCodec::deserialize_binary(tampered).ok());

    const std::string js = TimelineTraceCodec::to_json(tr);
    assert(js.find("\"environment_tag\":\"SIMULATED\"") != std::string::npos);

    const std::string fpath = "/tmp/fv_phase5_6_trace.fvtl";
    assert(TimelineTraceCodec::save_binary_file(tr, fpath).ok());
    const auto loaded = TimelineTraceCodec::load_binary_file(fpath);
    std::remove(fpath.c_str());
    assert(loaded.ok());
    assert(loaded.value() == tr);

    tl.stop();
    assert(tl.playback_state() == TimelinePlaybackState::Completed);
}

void test_determinism_switch_scenario_and_tsan() {
    EmergencyTimelineEngine tl("p56-tsan");
    assert(tl.initialize_preset(ScenarioPresetKind::GasLeak, 11ULL).ok());
    assert(tl.run_until(10.0, 2.0).ok());

    // Switch cleanly onto a second scenario without leftover events/sensors
    assert(tl.initialize_preset(ScenarioPresetKind::ElectricalFire, 22ULL).ok());
    assert(tl.tick_count() == 0U);
    assert(tl.start().ok());

    std::thread driver([&]() {
        for (int i = 0; i < 20; ++i) {
            (void)tl.step(0.5);
        }
    });
    std::thread reader([&]() {
        for (int i = 0; i < 20; ++i) {
            (void)tl.latest_world_packet();
            (void)tl.export_trace();
            (void)tl.milestones();
            (void)tl.checkpoints();
            (void)tl.playback_state();
        }
    });
    driver.join();
    reader.join();

    tl.reset();
    assert(tl.tick_count() == 0U);
    assert(tl.elapsed_seconds() <= 1e-9);
}

} // namespace

int main() {
    test_lifecycle_playback_scaling_and_milestones();
    test_seek_checkpoints_runtime_injection_world_packet_and_fvtl_codec();
    test_determinism_switch_scenario_and_tsan();
    std::cout << "phase5_6_emergency_timeline_test: ALL PASSED\n";
    return 0;
}
