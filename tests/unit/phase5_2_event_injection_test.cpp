#include "firevision/core/ownership.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/simulation/simulation.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::simulation::EventInjectionEngine>);

namespace {

using namespace firevision;
using namespace firevision::simulation;

InjectedEventSpec make_ev(std::uint64_t id,
                          InjectedEventKind kind,
                          SimulationEventPriority prio,
                          double time_s,
                          std::uint64_t room_id = 101ULL) {
    InjectedEventSpec e{};
    e.event_id = id;
    e.kind = kind;
    e.priority = prio;
    e.trigger_time_s = time_s;
    e.target_room_id = room_id;
    e.environment_tag = kSimulatedEnvironmentTag;
    return e;
}

void test_all_16_event_kinds_and_bus_publication() {
    events::EventBus bus(events::EventBusConfig{1024U, events::BackpressurePolicy::RejectNewest});
    std::vector<events::BusEvent> received;
    auto sub = std::make_shared<events::FunctionSubscriber>(
        [&](const events::BusEvent& ev) { received.push_back(ev); });
    const auto sub_id = bus.subscribe_filtered(events::EventFilter{}, *sub);
    assert(sub_id != 0U);

    EventInjectionEngine injector("p52-all-16", 1'000'000'000ULL, 101ULL);
    injector.attach_event_bus(&bus);

    std::vector<InjectedEventSpec> batch;
    for (std::size_t i = 0U; i < kInjectedEventKindCount; ++i) {
        const auto kind = static_cast<InjectedEventKind>(i);
        InjectedEventSpec spec = make_ev(
            static_cast<std::uint64_t>(i + 1U), kind,
            (i % 2U == 0U) ? SimulationEventPriority::High : SimulationEventPriority::Critical,
            static_cast<double>(i + 1U) * 0.5, 200ULL + static_cast<std::uint64_t>(i));
        spec.target_floor_id = 2ULL;
        spec.target_door_id = 300ULL + static_cast<std::uint64_t>(i);
        spec.target_sensor_id = 400ULL + static_cast<std::uint64_t>(i);
        spec.target_camera_id = 500ULL + static_cast<std::uint64_t>(i);
        spec.target_zone_id = 600ULL + static_cast<std::uint64_t>(i);
        spec.target_occupant_id = 700ULL + static_cast<std::uint64_t>(i);
        spec.target_firefighter_id = 800ULL + static_cast<std::uint64_t>(i);
        if (kind == InjectedEventKind::ManualOverride) {
            spec.manual_override_key = "ventilation.mode";
            spec.manual_override_value = "purge";
        }
        batch.push_back(std::move(spec));
    }

    const auto res = injector.schedule_batch(std::move(batch));
    assert(res.ok());
    assert(res.value().valid);

    const std::size_t dispatched = injector.step_until(10.0);
    assert(dispatched == kInjectedEventKindCount);
    (void)dispatched;
    assert(injector.journal().size() == kInjectedEventKindCount);

    const auto st = injector.statistics();
    assert(st.executed_count == kInjectedEventKindCount);
    assert(st.bus_published_count == kInjectedEventKindCount);
    assert(st.bus_rejected_count == 0U);
    (void)st;

    const auto world = injector.world_effects();
    assert(world.environment_tag == kSimulatedEnvironmentTag);
    assert(world.room_effects.at(200ULL).has_active_fire);
    assert(world.room_effects.at(201ULL).smoke_density_ratio > 0.0);
    assert(world.door_open_states.at(302ULL) == false);
    assert(world.door_open_states.at(303ULL) == true);
    assert(!world.power_failed_floors.empty());
    assert(!world.failed_camera_ids.empty());
    assert(!world.failed_sensor_ids.empty());
    assert(!world.comm_loss_zones.empty());
    assert(world.room_effects.at(208ULL).explosion_damage_ratio > 0.0);
    assert(world.room_effects.at(209ULL).flashover_occurred);
    assert(world.room_effects.at(210ULL).water_depth_m > 0.0);
    assert(world.room_effects.at(211ULL).gas_ppm > 0.0);
    assert(!world.collapsed_occupant_ids.empty());
    assert(!world.mayday_firefighter_ids.empty());
    assert(!world.pass_alarm_firefighter_ids.empty());
    assert(world.manual_overrides.size() == 1U);
    assert(world.manual_overrides[0].key == "ventilation.mode");

    const std::size_t delivered = bus.dispatch_pending();
    assert(delivered == kInjectedEventKindCount);
    (void)delivered;
    assert(received.size() == kInjectedEventKindCount);
    for (const auto& ev : received) {
        assert(ev.metadata.source.component == "firevision.simulation.event_injector");
        bool has_sim = false;
        for (const auto& attr : ev.metadata.attributes) {
            if (attr.first == "environment" && attr.second == kSimulatedEnvironmentTag) {
                has_sim = true;
            }
        }
        assert(has_sim);
        (void)has_sim;
    }
    bus.unsubscribe(sub_id);
}

void test_priority_dependency_dag_and_validator_rejections() {
    EventInjectionEngine injector("p52-dag");

    // Validation rejections: wrong env tag, empty override key, self-dependency, missing dep, cycle
    InjectedEventSpec bad_env = make_ev(1U, InjectedEventKind::FireStarts, SimulationEventPriority::High, 1.0);
    bad_env.environment_tag = "PRODUCTION";
    assert(!injector.schedule_event(bad_env).ok());

    InjectedEventSpec bad_ov = make_ev(2U, InjectedEventKind::ManualOverride, SimulationEventPriority::Low, 1.0);
    assert(!injector.schedule_event(bad_ov).ok());

    InjectedEventSpec self_dep = make_ev(3U, InjectedEventKind::SmokeAppears, SimulationEventPriority::Normal, 1.0);
    self_dep.depends_on_event_ids = {3U};
    assert(!injector.schedule_event(self_dep).ok());

    InjectedEventSpec a = make_ev(10U, InjectedEventKind::FireStarts, SimulationEventPriority::Normal, 2.0);
    a.depends_on_event_ids = {11U};
    InjectedEventSpec b = make_ev(11U, InjectedEventKind::Flashover, SimulationEventPriority::Critical, 1.0);
    b.depends_on_event_ids = {10U};
    const auto cycle_rep = EventInjectionValidator::validate_schedule({a, b});
    assert(!cycle_rep.valid);
    assert(!injector.schedule_batch({a, b}).ok());

    // Deterministic priority + timestamp + dependency resolution
    // Event 200 (Low, t=5.0) is prerequisite; Event 201 (Critical, t=5.0, depends on 200)
    // Event 202 (High, t=5.0, no deps); Event 203 (Critical, t=2.0)
    InjectedEventSpec e203 = make_ev(203U, InjectedEventKind::GasRelease, SimulationEventPriority::Critical, 2.0, 101ULL);
    InjectedEventSpec e200 = make_ev(200U, InjectedEventKind::FireStarts, SimulationEventPriority::Low, 5.0, 102ULL);
    InjectedEventSpec e202 = make_ev(202U, InjectedEventKind::SmokeAppears, SimulationEventPriority::High, 5.0, 103ULL);
    InjectedEventSpec e201 = make_ev(201U, InjectedEventKind::Flashover, SimulationEventPriority::Critical, 5.0, 102ULL);
    e201.depends_on_event_ids = {200U};

    assert(injector.schedule_batch({e200, e201, e202, e203}).ok());
    assert(injector.step_until(5.0) == 4U);

    const auto j = injector.journal();
    assert(j.size() == 4U);
    assert(j[0].event_id == 203U); // t=2.0 first
    assert(j[1].event_id == 202U); // t=5.0 High before Low (e201 blocked until e200 runs)
    assert(j[2].event_id == 200U); // t=5.0 Low prerequisite
    assert(j[3].event_id == 201U); // t=5.0 Critical unlocked immediately after e200

    // AnyRequired dependency test
    InjectedEventSpec any_ev = make_ev(300U, InjectedEventKind::DoorCloses, SimulationEventPriority::Normal, 6.0);
    any_ev.depends_on_event_ids = {201U, 301U};
    any_ev.dependency_mode = DependencyMode::AnyRequired;
    InjectedEventSpec unexecuted = make_ev(301U, InjectedEventKind::PowerFailure, SimulationEventPriority::Low, 100.0);
    assert(injector.schedule_batch({unexecuted, any_ev}).ok());
    assert(injector.step_until(6.0) == 1U);
    assert(injector.event_status(300U) == InjectedEventStatus::Executed);
}

void test_transactional_rollback_and_cascade() {
    EventInjectionEngine injector("p52-rollback");
    InjectedEventSpec s1 = make_ev(1U, InjectedEventKind::FireStarts, SimulationEventPriority::Normal, 1.0, 10U);
    InjectedEventSpec s2 = make_ev(2U, InjectedEventKind::Flashover, SimulationEventPriority::High, 2.0, 10U);
    s2.depends_on_event_ids = {1U};
    InjectedEventSpec s3 = make_ev(3U, InjectedEventKind::WaterLeakage, SimulationEventPriority::Normal, 3.0, 20U);

    assert(injector.schedule_batch({s1, s2, s3}).ok());
    assert(injector.step_until(3.0) == 3U);
    assert(injector.world_effects().room_effects.at(10U).flashover_occurred);
    assert(injector.world_effects().room_effects.at(20U).water_depth_m > 0.0);

    // Roll back last (s3) -> room 20 clears, room 10 keeps flashover
    assert(injector.rollback_last().ok());
    assert(injector.world_effects().room_effects.count(20U) == 0U);
    assert(injector.world_effects().room_effects.at(10U).flashover_occurred);

    // Immediate inject_now & selective rollback_event(1) -> cascades s2 rollback cleanly!
    const auto inj_res = injector.inject_now(
        make_ev(4U, InjectedEventKind::SmokeAppears, SimulationEventPriority::High, 0.0, 30U));
    assert(inj_res.ok());
    assert(injector.world_effects().room_effects.at(30U).smoke_density_ratio > 0.0);

    const auto rb_res = injector.rollback_event(1U);
    assert(rb_res.ok());
    assert(rb_res.value() == 2U); // s1 + dependent s2 rolled back
    assert(injector.world_effects().room_effects.count(10U) == 0U);
    // Independent event 4 remains active
    assert(injector.world_effects().room_effects.at(30U).smoke_density_ratio > 0.0);

    // rollback_to_sequence(0) reverts everything cleanly
    const auto rb_all = injector.rollback_to_sequence(0U);
    assert(rb_all.ok());
    assert(injector.world_effects().room_effects.empty());
}

void test_replay_fvej_codec_timeline_and_tsan() {
    const ScenarioDefinition scenario =
        ScenarioCatalog::create_preset(ScenarioPresetKind::TransformerExplosion, 42ULL);

    EventInjectionEngine engine_a("p52-replay", scenario.start_time_ns, 42ULL);
    const auto imp = engine_a.import_scenario_timeline(scenario);
    assert(imp.ok());
    assert(imp.value() == scenario.timeline.size());

    const std::size_t run1_count = engine_a.step_until(1000.0);
    assert(run1_count == scenario.timeline.size());
    (void)run1_count;
    const auto world1 = engine_a.world_effects();
    const auto journal1 = engine_a.journal();

    // Reset & deterministic replay must match bit-for-bit
    engine_a.reset_for_replay();
    assert(engine_a.journal().empty());
    assert(engine_a.world_effects().room_effects.empty());
    assert(engine_a.step_until(1000.0) == run1_count);
    assert(engine_a.world_effects() == world1);
    assert(engine_a.journal() == journal1);

    // FVEJ binary serialization + file persistence + tamper detection + fresh engine replay
    const auto bundle = engine_a.export_replay_bundle();
    const auto bin = EventInjectionReplayCodec::serialize_binary(bundle);
    const auto dec = EventInjectionReplayCodec::deserialize_binary(bin);
    assert(dec.ok());
    assert(dec.value() == bundle);

    std::vector<std::uint8_t> tampered = bin;
    tampered[tampered.size() / 2U] ^= 0x5AU;
    assert(!EventInjectionReplayCodec::deserialize_binary(tampered).ok());

    const std::string json_str = EventInjectionReplayCodec::to_json(bundle);
    assert(json_str.find("\"environment_tag\":\"SIMULATED\"") != std::string::npos);

    const std::string fpath = "/tmp/fv_phase5_2_replay.fvej";
    assert(EventInjectionReplayCodec::save_binary_file(bundle, fpath).ok());
    const auto loaded = EventInjectionReplayCodec::load_binary_file(fpath);
    std::remove(fpath.c_str());
    assert(loaded.ok());
    assert(loaded.value() == bundle);

    EventInjectionEngine engine_b("p52-replay-clone");
    assert(engine_b.load_replay_bundle(loaded.value()).ok());
    assert(engine_b.step_until(1000.0) == run1_count);
    assert(engine_b.world_effects() == world1);

    // Concurrent TSan check with EventBus attached
    events::EventBus bus(events::EventBusConfig{512U, events::BackpressurePolicy::DropOldest});
    engine_b.reset_for_replay();
    engine_b.attach_event_bus(&bus);

    std::thread driver([&]() {
        for (int i = 0; i < 30; ++i) {
            (void)engine_b.step_by(5.0);
        }
    });
    std::thread observer([&]() {
        for (int i = 0; i < 30; ++i) {
            (void)engine_b.world_effects();
            (void)engine_b.journal();
            (void)engine_b.statistics();
            (void)bus.dispatch_pending();
        }
    });
    driver.join();
    observer.join();
    assert(engine_b.world_effects() == world1);
}

} // namespace

int main() {
    test_all_16_event_kinds_and_bus_publication();
    test_priority_dependency_dag_and_validator_rejections();
    test_transactional_rollback_and_cascade();
    test_replay_fvej_codec_timeline_and_tsan();
    std::cout << "phase5_2_event_injection_test: ALL PASSED\n";
    return 0;
}
