#include "firevision/core/ownership.hpp"
#include "firevision/digital_twin/rendering/building_renderer.hpp"
#include "firevision/simulation/simulation.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <thread>
#include <vector>

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::simulation::ScenarioEngine>);

namespace {

using namespace firevision;
using namespace firevision::simulation;

void test_all_16_presets_validate_and_roundtrip() {
    const auto presets = ScenarioCatalog::all_presets();
    assert(presets.size() == kScenarioPresetCount);
    assert(presets.size() == 16U);

    for (const auto p : presets) {
        ScenarioDefinition def = ScenarioCatalog::create_preset(p, 777ULL);
        assert(def.preset == p);
        assert(def.environment_tag == kSimulatedEnvironmentTag);
        assert(!def.fire_origins.empty());
        assert(def.total_occupant_count() > 0U);
        assert(!def.firefighters.empty());
        assert(!def.sensors.empty());
        assert(!def.objectives.empty());
        assert(!def.timeline.empty());
        assert(!def.success_conditions.empty());
        assert(!def.failure_conditions.empty());

        const ScenarioValidationReport rep = ScenarioValidator::validate(def);
        assert(rep.valid);
        assert(rep.errors.empty());

        // Binary FVSM codec roundtrip & tamper detection
        std::vector<std::uint8_t> bin = ScenarioCodec::serialize_binary(def);
        const auto dec = ScenarioCodec::deserialize_binary(bin);
        assert(dec.ok());
        assert(dec.value() == def);

        std::vector<std::uint8_t> tampered = bin;
        tampered[tampered.size() / 2U] ^= 0xFFU;
        assert(!ScenarioCodec::deserialize_binary(tampered).ok());

        const std::string js = ScenarioCodec::to_json(def);
        assert(js.find("\"environment_tag\":\"SIMULATED\"") != std::string::npos);
    }

    // Disk save/load check
    const ScenarioDefinition hospital =
        ScenarioCatalog::create_preset(ScenarioPresetKind::HospitalEvacuation, 99ULL);
    const std::string fpath = "/tmp/fv_phase5_1_hospital.fvsm";
    assert(ScenarioCodec::save_binary_file(hospital, fpath).ok());
    const auto loaded = ScenarioCodec::load_binary_file(fpath);
    std::remove(fpath.c_str());
    assert(loaded.ok());
    assert(loaded.value() == hospital);
}

void test_validator_rejects_bad_scenarios() {
    ScenarioDefinition bad = ScenarioCatalog::create_preset(ScenarioPresetKind::KitchenFire);
    bad.scenario_id = 0U;
    bad.environment_tag = "PRODUCTION";
    bad.building.floor_count = 0U;
    bad.weather.relative_humidity_pct = 125.0;
    bad.firefighters[0].initial_scba_bar = 500.0;
    bad.timeline.push_back({1.0, "OutOfOrder", "Invalid timestamp", 1U, 101U, 0.5, ""});

    const ScenarioValidationReport rep = ScenarioValidator::validate(bad);
    assert(!rep.valid);
    assert(rep.errors.size() >= 6U);

    ScenarioEngine engine("val-test");
    assert(!engine.register_scenario(bad).ok());
}

void test_engine_lifecycle_outcomes_twin_integration_and_tsan() {
    ScenarioEngine engine("p51-engine");
    engine.load_builtin_catalog(42ULL);
    assert(engine.registered_ids().size() == 16U);

    assert(engine.activate_preset(ScenarioPresetKind::OfficeFire, 42ULL).ok());
    assert(engine.execution_status() == ScenarioExecutionStatus::Running);

    // Feed generated building geometry into Phase 4 BuildingRenderer
    const auto geo_res = engine.build_active_building_geometry();
    assert(geo_res.ok());
    digital_twin::BuildingRenderer twin_renderer;
    twin_renderer.load_building(geo_res.value());
    const auto rframe = twin_renderer.render_frame(0.016);
    assert(rframe != nullptr);
    assert(!rframe->meshes.empty());
    bool saw_simulated_room = false;
    for (const auto& mb : rframe->meshes) {
        if (mb.entity.kind == digital_twin::EntityKind::Room) {
            assert(mb.epistemic == digital_twin::EpistemicVisualStatus::Simulated);
            saw_simulated_room = true;
        }
    }
    assert(saw_simulated_room);

    // Advance deterministic SimulationClock
    engine.step_clock(5.0);
    assert(engine.elapsed_seconds() >= 4.99);

    // Evaluate success condition
    ScenarioOutcomeInputs ok_in;
    ok_in.elapsed_s = 120.0;
    ok_in.evacuated_occupants = 48U;
    ok_in.remaining_occupants = 0U;
    ok_in.unresolved_maydays = 0U;
    ok_in.min_scba_bar = 180.0;
    const auto s_eval = engine.evaluate_outcomes(ok_in);
    assert(s_eval.status == ScenarioExecutionStatus::Succeeded);

    // Reset and evaluate failure condition (SCBA empty)
    engine.reset_active_scenario();
    assert(engine.execution_status() == ScenarioExecutionStatus::Running);
    assert(engine.elapsed_seconds() <= 0.001);

    ScenarioOutcomeInputs fail_in;
    fail_in.min_scba_bar = 2.0;
    const auto f_eval = engine.evaluate_outcomes(fail_in);
    assert(f_eval.status == ScenarioExecutionStatus::Failed);
    assert(!f_eval.triggered_failure_rules.empty());

    // Thread-safety smoke check under TSan
    engine.reset_active_scenario();
    std::thread stepper([&]() {
        for (int i = 0; i < 40; ++i) {
            engine.step_clock(0.02);
        }
    });
    std::thread reader([&]() {
        for (int i = 0; i < 40; ++i) {
            (void)engine.active_scenario();
            (void)engine.simulation_time();
            (void)engine.execution_status();
        }
    });
    stepper.join();
    reader.join();
}

} // namespace

int main() {
    test_all_16_presets_validate_and_roundtrip();
    test_validator_rejects_bad_scenarios();
    test_engine_lifecycle_outcomes_twin_integration_and_tsan();
    std::cout << "phase5_1_scenario_engine_test: ALL PASSED\n";
    return 0;
}
