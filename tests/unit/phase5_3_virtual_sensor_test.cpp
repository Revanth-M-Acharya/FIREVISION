#include "firevision/core/ownership.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/simulation/simulation.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::simulation::VirtualSensorSimulator>);

namespace {

using namespace firevision;
using namespace firevision::simulation;

VirtualSensorProfile make_prof(std::uint64_t id,
                               VirtualSensorKind kind,
                               double hz = 2.0,
                               double delay_ms = 0.0) {
    VirtualSensorProfile p{};
    p.sensor_id = id;
    p.kind = kind;
    p.building_id = 1U;
    p.floor_id = 1U;
    p.zone_id = 10U;
    p.room_id = 101U;
    p.door_id = 501U;
    p.window_id = 601U;
    p.firefighter_id = 901U;
    p.sampling_hz = hz;
    p.fault_model.delay_ms = delay_ms;
    p.environment_tag = kSimulatedEnvironmentTag;
    return p;
}

void test_all_18_sensor_kinds_and_facility_bus_bridge() {
    events::EventBus bus(events::EventBusConfig{1024U, events::BackpressurePolicy::RejectNewest});
    std::vector<events::BusEvent> received;
    auto sub = std::make_shared<events::FunctionSubscriber>(
        [&](const events::BusEvent& ev) { received.push_back(ev); });
    const auto sub_id = bus.subscribe_filtered(events::EventFilter{}, *sub);
    assert(sub_id != 0U);

    VirtualSensorSimulator sim("p53-all-18", 1'000'000'000ULL, 777ULL);
    sim.attach_event_bus(&bus);

    for (std::size_t i = 0U; i < kVirtualSensorKindCount; ++i) {
        const auto kind = static_cast<VirtualSensorKind>(i);
        assert(sim.register_sensor(make_prof(static_cast<std::uint64_t>(i + 1U), kind, 1.0, 0.0)).ok());
        (void)kind;
    }

    VirtualEnvironmentStimulus stim{};
    RoomPhysicalStimulus r{};
    r.room_id = 101U;
    r.floor_id = 1U;
    r.zone_id = 10U;
    r.temperature_c = 145.0;
    r.smoke_density_ratio = 0.65;
    r.gas_ppm = 450.0;
    r.co_ppm = 85.0;
    r.co2_ppm = 3200.0;
    r.humidity_pct = 55.0;
    r.pressure_kpa = 102.5;
    r.heat_flux_kw_m2 = 12.5;
    r.flame_present = true;
    r.occupant_count = 4U;
    r.motion_intensity = 0.9;
    r.radar_targets = 4U;
    r.window_open = true;
    stim.rooms[101U] = r;
    stim.door_open_states[501U] = true;
    stim.window_open_states[601U] = true;
    stim.responders[901U] = ResponderPhysicalStimulus{901U, 195.0, 142.0, 38.1, 52.0, false, false};

    const auto frames = sim.step(0.1, stim);
    assert(frames.size() == kVirtualSensorKindCount);
    for (const auto& f : frames) {
        assert(f.environment_tag == kSimulatedEnvironmentTag);
        assert(f.sample.simulated);
        assert(f.sample.quality == sensors::SensorDataQuality::Simulated);
        assert(f.sample.confidence > 0.5);
        (void)f;
    }
    // Check SCBA + FirefighterBiometrics + Vision + Scalar values
    assert(std::fabs(frames[16].scba_pressure_bar - 195.0) < 1e-6);
    assert(std::fabs(frames[17].heart_rate_bpm - 142.0) < 1e-6);
    assert(frames[0].sample.frame_width == 320U);
    assert(frames[1].sample.frame_width == 1280U);
    assert(frames[10].sample.binary_state);
    assert(frames[13].sample.integer_count == 4);

    assert(bus.dispatch_pending() == kVirtualSensorKindCount);
    assert(received.size() == kVirtualSensorKindCount);
    bus.unsubscribe(sub_id);

    // ScenarioFacilitySnapshot provisioning + EventInjection effects integration
    ScenarioEngine sc_eng("p53-sc");
    assert(sc_eng.activate_preset(ScenarioPresetKind::OfficeFire, 42ULL).ok());
    const auto fac = sc_eng.build_facility_snapshot();
    assert(fac.ok());

    VirtualSensorSimulator fac_sim("p53-fac");
    const auto added = fac_sim.register_from_facility(fac.value());
    assert(added.ok());
    assert(added.value() == fac.value().sensors.size());
}

void test_noise_delay_packet_loss_drift_false_pos_neg_battery_offline_and_cadence() {
    // 1. Delay + sampling frequency + calibration drift + noise + random error
    VirtualSensorSimulator sim("p53-faults", 0ULL, 12345ULL);

    VirtualSensorProfile delayed = make_prof(1U, VirtualSensorKind::Temperature, 2.0, 200.0);
    delayed.fault_model.calibration_bias_offset = 2.0;
    delayed.fault_model.drift_rate_per_hour = 360.0; // +0.1 C per second -> +0.05 C per 0.5s sample
    delayed.fault_model.noise_stddev = 0.5;
    assert(sim.register_sensor(delayed).ok());

    VirtualEnvironmentStimulus stim{};
    stim.rooms[101U].room_id = 101U;
    stim.rooms[101U].temperature_c = 25.0;

    // Step 0.05s: sampled at t=0.0, delay=200ms -> held in delayed buffer
    const auto step1 = sim.step(0.05, stim);
    assert(step1.empty());
    assert(sim.statistics().pending_delayed_frames == 1U);

    // Step +0.20s (t=0.25s >= 0.20s): first sample now releases with latency_ms == 200
    const auto step2 = sim.step(0.20, stim);
    assert(step2.size() == 1U);
    assert(std::fabs(step2[0].latency_ms - 200.0) < 1e-6);
    assert(step2[0].sample.receive_time.nanoseconds() - step2[0].sample.event_time.nanoseconds() ==
           200'000'000ULL);
    assert(step2[0].applied_drift > 2.0);
    assert(std::fabs(step2[0].sample.calibrated_value -
                     (step2[0].sample.raw_value + step2[0].applied_drift)) < 1e-9);

    assert(sim.reset_calibration_drift(1U).ok());

    // 2. Packet loss 100%, False Positive 100%, False Negative 100%, Random Error 100%
    VirtualSensorSimulator fault_sim("p53-rates", 0ULL, 999ULL);

    VirtualSensorProfile p_loss = make_prof(10U, VirtualSensorKind::CO, 10.0, 0.0);
    p_loss.fault_model.packet_loss_rate = 1.0;
    assert(fault_sim.register_sensor(p_loss).ok());

    VirtualSensorProfile p_fp = make_prof(11U, VirtualSensorKind::FlameDetector, 10.0, 0.0);
    p_fp.fault_model.false_positive_rate = 1.0;
    assert(fault_sim.register_sensor(p_fp).ok());

    VirtualSensorProfile p_fn = make_prof(12U, VirtualSensorKind::Smoke, 10.0, 0.0);
    p_fn.fault_model.false_negative_rate = 1.0;
    assert(fault_sim.register_sensor(p_fn).ok());

    VirtualSensorProfile p_re = make_prof(13U, VirtualSensorKind::Pressure, 10.0, 0.0);
    p_re.fault_model.random_error_rate = 1.0;
    p_re.fault_model.random_error_magnitude = 40.0;
    assert(fault_sim.register_sensor(p_re).ok());

    VirtualEnvironmentStimulus s2{};
    s2.rooms[101U].room_id = 101U;
    s2.rooms[101U].flame_present = false; // triggers FP on p_fp
    s2.rooms[101U].smoke_density_ratio = 0.80; // triggers FN on p_fn
    s2.rooms[101U].pressure_kpa = 101.325;

    const auto out2 = fault_sim.step(0.01, s2);
    assert(out2.size() == 3U); // p_loss dropped!
    assert(out2[0].sensor_id == 11U && out2[0].is_false_positive && out2[0].sample.binary_state);
    assert(out2[1].sensor_id == 12U && out2[1].is_false_negative && out2[1].sample.raw_value < 5.0);
    assert(out2[2].sensor_id == 13U && out2[2].is_random_error &&
           std::fabs(out2[2].sample.raw_value - 101.325) > 35.0);

    // 3. Battery depletion + offline transitions + EventInjection failures bridge
    VirtualSensorProfile p_bat = make_prof(14U, VirtualSensorKind::Gas, 1.0, 0.0);
    p_bat.battery_percent = 1.0;
    p_bat.battery_drain_per_sample_pct = 1.0;
    assert(fault_sim.register_sensor(p_bat).ok());
    const auto bat_step = fault_sim.step(0.5, s2);
    bool emitted_14 = false;
    for (const auto& f : bat_step) {
        if (f.sensor_id == 14U) emitted_14 = true;
    }
    assert(!emitted_14); // Drained to 0% -> offline
    (void)emitted_14;
    assert(!fault_sim.find_sensor(14U)->online);

    // Phase 5.2 effects -> offline camera + sensor + power failure
    SimulationWorldEffectsSnapshot eff{};
    eff.failed_sensor_ids = {13U};
    eff.comm_loss_zones = {10U};
    const auto merged_stim = apply_event_effects_to_stimulus(s2, eff);
    const auto after_eff = fault_sim.step(0.5, merged_stim);
    assert(after_eff.empty()); // comms loss in zone 10 silences all zone-10 sensors!
}

void test_determinism_validation_and_tsan() {
    VirtualSensorProfile bad{};
    bad.sensor_id = 0U;
    bad.environment_tag = "HARDWARE";
    bad.sampling_hz = 0.0;
    bad.fault_model.packet_loss_rate = 1.5;
    const auto rep = VirtualSensorValidator::validate_profile(bad);
    assert(!rep.valid);
    assert(rep.errors.size() >= 4U);

    auto run_sim = [](std::uint64_t seed) {
        VirtualSensorSimulator s("det", 0ULL, seed);
        VirtualSensorProfile p = make_prof(1U, VirtualSensorKind::Smoke, 5.0, 10.0);
        p.fault_model.noise_stddev = 1.2;
        p.fault_model.drift_rate_per_hour = 12.0;
        p.fault_model.packet_loss_rate = 0.1;
        assert(s.register_sensor(p).ok());
        VirtualEnvironmentStimulus st{};
        st.rooms[101U].room_id = 101U;
        st.rooms[101U].smoke_density_ratio = 0.4;
        std::vector<VirtualSensorTelemetryFrame> total;
        for (int i = 0; i < 10; ++i) {
            auto batch = s.step(0.2, st);
            total.insert(total.end(), batch.begin(), batch.end());
        }
        return total;
    };
    const auto r1 = run_sim(555ULL);
    const auto r2 = run_sim(555ULL);
    assert(!r1.empty());
    assert(r1 == r2);

    // Concurrent TSan check
    VirtualSensorSimulator ts_sim("p53-tsan", 0ULL, 100ULL);
    assert(ts_sim.register_sensor(make_prof(1U, VirtualSensorKind::Temperature, 10.0, 0.0)).ok());
    VirtualEnvironmentStimulus st{};
    st.rooms[101U].room_id = 101U;
    st.rooms[101U].temperature_c = 70.0;

    std::thread driver([&]() {
        for (int i = 0; i < 40; ++i) {
            (void)ts_sim.step(0.1, st);
        }
    });
    std::thread reader([&]() {
        for (int i = 0; i < 40; ++i) {
            (void)ts_sim.statistics();
            (void)ts_sim.latest_frame(1U);
            (void)ts_sim.sensors();
        }
    });
    driver.join();
    reader.join();
}

} // namespace

int main() {
    test_all_18_sensor_kinds_and_facility_bus_bridge();
    test_noise_delay_packet_loss_drift_false_pos_neg_battery_offline_and_cadence();
    test_determinism_validation_and_tsan();
    std::cout << "phase5_3_virtual_sensor_test: ALL PASSED\n";
    return 0;
}
