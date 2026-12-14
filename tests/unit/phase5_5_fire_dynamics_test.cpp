#include "firevision/core/ownership.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/simulation/simulation.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>
#include <thread>

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::simulation::FireDynamicsSimulator>);

namespace {

using namespace firevision;
using namespace firevision::simulation;

FireDynamicsRoomState make_room(std::uint64_t id,
                                std::uint64_t floor_id,
                                sensors::FireMaterialClass mat,
                                bool sprinkler_installed) {
    FireDynamicsRoomState rm{};
    rm.room_id = id;
    rm.floor_id = floor_id;
    rm.zone_id = floor_id;
    rm.area_m2 = 40.0;
    rm.volume_m3 = 120.0;
    rm.sprinkler_installed = sprinkler_installed;
    rm.material_class = mat;
    rm.material = sensors::default_material_profile(mat);
    rm.initial_fuel_mj = rm.material.fuel_load_mj_per_m2 * rm.area_m2;
    rm.remaining_fuel_mj = rm.initial_fuel_mj;
    rm.environment_tag = kSimulatedEnvironmentTag;
    return rm;
}

void test_materials_growth_flashover_room_ignition_and_floor_spread() {
    // 1. HazardousFuel vs FireRetardant burn growth rate
    FireDynamicsSimulator cmp("p55-mat");
    assert(cmp.add_room(make_room(1U, 1U, sensors::FireMaterialClass::HazardousFuel, false)).ok());
    assert(cmp.add_room(make_room(2U, 1U, sensors::FireMaterialClass::FireRetardant, false)).ok());
    assert(cmp.set_window_open(1U, true).ok());
    assert(cmp.set_window_open(2U, true).ok());
    assert(cmp.ignite_room(1U, 200.0, 0.2, 150.0).ok());
    assert(cmp.ignite_room(2U, 200.0, 0.2, 150.0).ok());
    cmp.step(20.0);
    const auto r_haz = cmp.find_room(1U).value();
    const auto r_ret = cmp.find_room(2U).value();
    assert(r_haz.heat_release_rate_kw > r_ret.heat_release_rate_kw);
    assert(r_haz.temperature_c > r_ret.temperature_c);

    // 2. Unsprinklered fire -> Flashover + Horizontal Room Ignition + Upward Floor Spread + HVAC dampers
    events::EventBus bus(events::EventBusConfig{512U, events::BackpressurePolicy::DropOldest});
    FireDynamicsSimulator spread("p55-spread");
    spread.attach_event_bus(&bus);
    assert(spread.add_room(make_room(101U, 1U, sensors::FireMaterialClass::HighFuelLoad, false)).ok());
    assert(spread.add_room(make_room(102U, 1U, sensors::FireMaterialClass::StandardCommercial, false)).ok());
    assert(spread.add_room(make_room(201U, 2U, sensors::FireMaterialClass::StandardCommercial, false)).ok());
    spread.add_portal(FireDynamicsPortal{1U, 101U, 102U, 501U, 3.0, false, true});
    spread.add_portal(FireDynamicsPortal{2U, 101U, 201U, 0U, 3.0, true, true});

    FireDynamicsHvacState hvac{};
    hvac.active = true;
    hvac.smoke_damper_auto_close = true;
    hvac.pressurized_stairwells = false;
    spread.set_hvac(hvac);

    assert(spread.ignite_room(101U, 800.0, 0.45, 380.0).ok());
    for (int i = 0; i < 60; ++i) {
        spread.step(2.0);
    }

    const auto r101 = spread.find_room(101U).value();
    const auto r102 = spread.find_room(102U).value();
    const auto r201 = spread.find_room(201U).value();
    const auto m = spread.metrics();

    assert(r101.flashover_occurred);
    assert(r101.visibility_m < 2.0);
    assert(r101.co_ppm > 100.0);
    assert(r101.co2_ppm > 1000.0);
    assert(r101.toxicity_index > 0.5);
    assert(r102.ignited); // horizontal room ignition
    assert(r201.ignited); // buoyant upward floor spread
    assert(m.affected_floors >= 2U);
    assert(spread.hvac_state().smoke_dampers_closed);
    assert(m.bus_published_count > 0U);
    (void)m;
    assert(bus.dispatch_pending() > 0U);
}

void test_suppression_doors_backdraft_and_window_ventilation() {
    // 1. Sprinkler + manual suppression knocks down active fire & cools room
    FireDynamicsSimulator sup("p55-sup");
    assert(sup.add_room(make_room(1U, 1U, sensors::FireMaterialClass::StandardCommercial, true)).ok());
    assert(sup.set_window_open(1U, true).ok());
    assert(sup.ignite_room(1U, 450.0, 0.6, 220.0).ok());
    assert(sup.set_suppression(1U, 500.0, true).ok());
    for (int i = 0; i < 20; ++i) {
        sup.step(1.0);
    }
    const auto suppressed = sup.find_room(1U).value();
    assert(suppressed.sprinkler_active);
    assert(!suppressed.ignited);
    assert(suppressed.temperature_c < 100.0);
    assert(suppressed.smoke_density_ratio < 0.35);

    // 2. Closed door isolation + O2 depletion -> Backdraft when door suddenly opens
    FireDynamicsSimulator bd("p55-bd");
    FireDynamicsRoomState sealed = make_room(10U, 1U, sensors::FireMaterialClass::HighFuelLoad, false);
    sealed.ignited = true;
    sealed.temperature_c = 340.0;
    sealed.heat_release_rate_kw = 650.0;
    sealed.oxygen_fraction = 0.11;
    assert(bd.add_room(sealed).ok());
    assert(bd.add_room(make_room(11U, 1U, sensors::FireMaterialClass::StandardCommercial, false)).ok());
    bd.add_portal(FireDynamicsPortal{1U, 10U, 11U, 701U, 2.5, false, false}); // closed!

    // Step with closed door: O2 stays low, unburned gases & backdraft_risk accumulate
    for (int i = 0; i < 15; ++i) {
        bd.step(1.0);
    }
    assert(bd.find_room(10U)->backdraft_risk >= 0.55);
    assert(bd.find_room(11U)->smoke_density_ratio < 0.15); // closed door isolates adjacent smoke

    // Open door -> sudden fresh air triggers Backdraft overpressure & temperature spike!
    const double p_before = bd.find_room(10U)->pressure_kpa;
    assert(bd.set_door_open(701U, true).ok());
    bd.step(1.0);
    const auto after_bd = bd.find_room(10U).value();
    assert(after_bd.backdraft_occurred);
    assert(after_bd.pressure_kpa > p_before + 10.0);
    (void)p_before;
    assert(bd.metrics().backdraft_events >= 1U);

    // Open window vents smoke quickly & improves visibility
    const double vis_before = after_bd.visibility_m;
    assert(bd.set_suppression(10U, 3000.0, false).ok());
    assert(bd.set_window_open(10U, true).ok());
    for (int i = 0; i < 30; ++i) {
        bd.step(1.0);
    }
    assert(bd.find_room(10U)->visibility_m > vis_before);
    (void)vis_before;
}

void test_closed_loop_multi_floor_scenario_and_tsan() {
    const ScenarioDefinition def =
        ScenarioCatalog::create_preset(ScenarioPresetKind::MultiFloorFire, 42ULL);
    ScenarioEngine sc_eng("p55-sc");
    assert(sc_eng.register_scenario(def).ok());
    assert(sc_eng.activate_scenario(def.scenario_id).ok());
    const auto fac = sc_eng.build_facility_snapshot().value();

    FireDynamicsSimulator fire_sim("p55-fire", def.start_time_ns);
    assert(fire_sim.init_from_scenario(def, fac).ok());

    HumanBehaviorSimulator human_sim("p55-hum", def.start_time_ns, 42ULL);
    assert(human_sim.init_from_facility(fac).ok());

    VirtualSensorSimulator sensor_sim("p55-sens", def.start_time_ns, 42ULL);
    assert(sensor_sim.register_from_facility(fac).ok());

    EventInjectionEngine inj("p55-inj", def.start_time_ns, 42ULL);
    assert(inj.import_scenario_timeline(def).ok());

    std::size_t total_frames = 0U;
    for (int i = 0; i < 15; ++i) {
        (void)inj.step_by(2.0);
        const auto effects = inj.world_effects();
        fire_sim.step(2.0, effects);

        const auto h_haz = fire_sim.export_to_human_hazards(hazards_from_world_effects(effects));
        human_sim.step(2.0, h_haz);

        auto stim = fire_sim.export_to_stimulus();
        stim = human_sim.export_to_stimulus(stim);
        stim = apply_event_effects_to_stimulus(stim, effects);
        total_frames += sensor_sim.step(2.0, stim).size();
    }
    assert(total_frames > 0U);
    (void)total_frames;
    assert(fire_sim.metrics().total_hrr_kw > 0.0);

    // Deterministic reset check
    const auto snap_end = fire_sim.rooms();
    fire_sim.reset();
    fire_sim.step(10.0);
    const auto run_a = fire_sim.rooms();
    fire_sim.reset();
    fire_sim.step(10.0);
    assert(fire_sim.rooms() == run_a);
    assert(snap_end != run_a || def.fire_origins.empty());

    // TSan concurrent stepping & metrics queries
    std::thread stepper([&]() {
        for (int i = 0; i < 30; ++i) {
            fire_sim.step(0.25);
        }
    });
    std::thread reader([&]() {
        for (int i = 0; i < 30; ++i) {
            (void)fire_sim.metrics();
            (void)fire_sim.export_to_stimulus();
            (void)fire_sim.export_to_human_hazards();
            (void)fire_sim.hvac_state();
        }
    });
    stepper.join();
    reader.join();
}

} // namespace

int main() {
    test_materials_growth_flashover_room_ignition_and_floor_spread();
    test_suppression_doors_backdraft_and_window_ventilation();
    test_closed_loop_multi_floor_scenario_and_tsan();
    std::cout << "phase5_5_fire_dynamics_test: ALL PASSED\n";
    return 0;
}
