#include "firevision/building_state/building_importer.hpp"
#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/simulation/simulation.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

namespace {

using namespace firevision;
using namespace firevision::simulation;

void test_benchmarks_all_16_presets_and_scaled_stress() {
    const auto suite = SimulationBenchmarkRunner::run_all_presets_suite(6.0, 2.0, 42ULL);
    assert(suite.environment_tag == kSimulatedEnvironmentTag);
    assert(suite.scenarios_benchmarked == kScenarioPresetCount);
    assert(suite.results.size() == kScenarioPresetCount);
    for (const auto& r : suite.results) {
        assert(r.ok);
        assert(r.environment_tag == kSimulatedEnvironmentTag);
        assert(r.ticks_executed >= 3U);
        assert(r.ticks_per_second > 0.0);
        assert(std::isfinite(r.avg_tick_us) && std::isfinite(r.p95_tick_us));
        (void)r;
    }

    // Large facility scale benchmark (20 floors, 160 rooms, 500 simulated occupants)
    SimulationBenchmarkConfig large{};
    large.preset = ScenarioPresetKind::MultiFloorFire;
    large.seed = 99ULL;
    large.duration_s = 10.0;
    large.step_dt_s = 1.0;
    large.warmup_ticks = 1U;
    large.override_floors = 20U;
    large.override_rooms_per_floor = 8U;
    large.override_occupants_per_floor = 25U;

    const auto big_res = SimulationBenchmarkRunner::run(large);
    assert(big_res.ok);
    assert(big_res.room_count == 160U);
    assert(big_res.agent_count >= 500U);
    assert(big_res.ticks_executed == 10U);
    assert(big_res.avg_tick_us < 100000.0); // < 100 ms/tick easily
}

void test_monte_carlo_sweep_determinism_and_trace_comparison() {
    MonteCarloSweepConfig cfg{};
    cfg.presets = {
        ScenarioPresetKind::KitchenFire,
        ScenarioPresetKind::OfficeFire,
        ScenarioPresetKind::GasLeak,
        ScenarioPresetKind::Flashover,
        ScenarioPresetKind::HospitalEvacuation,
    };
    cfg.seeds = {11ULL, 22ULL, 33ULL};
    cfg.horizon_s = 10.0;
    cfg.step_dt_s = 2.0;
    cfg.inject_randomized_faults = true;
    cfg.verify_replay_determinism = true;

    const auto rep = MonteCarloVerifier::run_sweep(cfg);
    assert(rep.environment_tag == kSimulatedEnvironmentTag);
    assert(rep.total_trials == 15U);
    assert(rep.passed_trials == 15U);
    assert(rep.failed_trials == 0U);
    assert(rep.invariant_violations.empty());
    for (const auto& t : rep.trials) {
        assert(t.invariants_ok);
        assert(t.determinism_verified);
        (void)t;
    }

    assert(MonteCarloVerifier::verify_determinism(
        ScenarioPresetKind::TransformerExplosion, 77ULL, 10.0, 2.0));

    // Trace comparison: identical replay vs variant with runtime fire/water injection
    EmergencyTimelineEngine tl_base("p57-base");
    assert(tl_base.initialize_preset(ScenarioPresetKind::OfficeFire, 42ULL).ok());
    assert(tl_base.run_until(12.0, 2.0).ok());
    const auto trace_base = tl_base.export_trace();

    EmergencyTimelineEngine tl_same("p57-same");
    assert(tl_same.initialize_preset(ScenarioPresetKind::OfficeFire, 42ULL).ok());
    assert(tl_same.run_until(12.0, 2.0).ok());
    const auto trace_same = tl_same.export_trace();

    const auto same_cmp = MonteCarloVerifier::compare_traces(trace_base, trace_same);
    assert(same_cmp.identical);
    assert(same_cmp.provenance_valid);
    assert(same_cmp.differences.empty());

    // Variant with heavy manual explosion + extra duration shifts thermal trace
    EmergencyTimelineEngine tl_var("p57-var");
    assert(tl_var.initialize_preset(ScenarioPresetKind::OfficeFire, 42ULL).ok());
    InjectedEventSpec boost{};
    boost.event_id = 88888ULL;
    boost.kind = InjectedEventKind::Flashover;
    boost.priority = SimulationEventPriority::Critical;
    boost.target_room_id = tl_var.latest_world_packet().facility.rooms.front().room_id;
    boost.magnitude = 2.0;
    assert(tl_var.inject_runtime_event(boost).ok());
    assert(tl_var.run_until(16.0, 2.0).ok());
    const auto trace_var = tl_var.export_trace();

    const auto var_cmp = MonteCarloVerifier::compare_traces(trace_base, trace_var);
    assert(!var_cmp.identical);
    assert(var_cmp.elapsed_delta_s > 1.0);
    assert(var_cmp.baseline_checksum != var_cmp.variant_checksum);
}

void test_simulation_to_world_state_manager_pipeline() {
    time::DefaultTimeProvider time_provider{};
    building_state::BuildingImporter importer(&time_provider);
    auto mgr_res = importer.import_into_world_manager(
        "tests/fixtures/synthetic_building_v1.json",
        time::Duration::from_seconds(60),
        time_provider);
    assert(mgr_res.ok());
    auto& wsm = *mgr_res.value();
    const std::uint64_t initial_ver = wsm.bsm_version();
    (void)initial_ver;

    const auto& model = wsm.static_digital_model().model();
    assert(!model.floors.floors.empty());
    assert(!model.zones.zones.empty());
    const auto floor_id = model.floors.floors.front().id;
    const auto zone_id = model.zones.zones.front().id;

    // Run simulation timeline
    EmergencyTimelineEngine sim("p57-bsm-bridge");
    assert(sim.initialize_preset(ScenarioPresetKind::OfficeFire, 42ULL).ok());
    assert(sim.start().ok());
    assert(sim.run_until(6.0, 2.0).ok());
    const auto pkt = sim.latest_world_packet();
    assert(pkt.environment_tag == kSimulatedEnvironmentTag);
    assert(!pkt.fire_rooms.empty());
    assert(!pkt.sensor_frames.empty());

    const auto ts_now = time_provider.steady_clock().now();

    time::TimeSyncMetadata tsync{};
    tsync.timestamp = ts_now;
    tsync.clock_id = "sim-bridge-clock";
    tsync.clock_kind = time::ClockKind::Simulation;
    tsync.monotonic_time = ts_now;
    tsync.source = "sim-bridge";
    tsync.sequence_number = 1U;
    tsync.latency = time::Duration::from_milliseconds(1);
    tsync.confidence = 0.99;
    tsync.sync_status = time::ClockSyncStatus::Synchronized;

    building_state::SensorRegistrationRecord reg{};
    reg.id = domain::ids::SensorId(9001U);
    reg.type = building_state::SensorType::SmokeDetector;
    reg.floor_id = floor_id;
    reg.zone_id = zone_id;
    reg.position = {4.0, 4.0, 2.8};
    reg.source_id = "sim-bridge";
    reg.provenance = building_state::ProvenanceKind::SyntheticDemo;
    reg.health = building_state::SensorHealthStatus::Online;
    reg.max_reading_age = time::Duration::from_seconds(30);
    reg.calibration.calibration_version = "sim-cal-v1";
    reg.calibration.calibrated_at = ts_now;
    reg.calibration.expires_at = time::Timestamp(
        ts_now.nanoseconds() + 3'600'000'000'000ULL, time::ClockDomain::Steady);
    reg.calibration.valid = true;

    building_state::UpdateEnvelope env_reg{"sim-bridge", 1U, tsync};
    const auto reg_st = wsm.register_sensor(env_reg, reg);
    assert(reg_st.ok());

    const auto& first_frame = pkt.sensor_frames.front();
    building_state::RawSensorMeasurement meas{};
    meas.sensor_id = reg.id;
    meas.sequence = 1U;
    meas.type = building_state::SensorType::SmokeDetector;
    meas.provenance = building_state::ProvenanceKind::SyntheticDemo;
    meas.quality = building_state::ReadingQuality::Simulated;
    meas.confidence = first_frame.sample.confidence;
    meas.event_time = ts_now;
    meas.receive_time = ts_now;
    meas.calibration_version = "sim-cal-v1";
    meas.smoke_density = units::SmokeDensity(
        std::clamp(pkt.fire_rooms.front().smoke_density_ratio, 0.0, 1.0));

    tsync.sequence_number = 2U;
    building_state::UpdateEnvelope env_meas{"sim-bridge", 2U, tsync};
    const auto meas_res = wsm.ingest_sensor_measurement(env_meas, meas);
    assert(meas_res.ok());

    const auto snap = wsm.snapshot();
    assert(snap.bsm_version > initial_ver);
    assert(!snap.sensors.empty());
}

} // namespace

int main() {
    test_benchmarks_all_16_presets_and_scaled_stress();
    test_monte_carlo_sweep_determinism_and_trace_comparison();
    test_simulation_to_world_state_manager_pipeline();
    std::cout << "phase5_7_benchmark_and_verification_test: ALL PASSED\n";
    return 0;
}
