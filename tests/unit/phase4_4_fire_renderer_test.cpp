#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

#include "firevision/core/ownership.hpp"
#include "firevision/digital_twin/digital_twin.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time.hpp"
#include "firevision/time/time_sync.hpp"
#include "test_harness.hpp"

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::FireRenderer>);

int main() {
    using namespace firevision;
    using namespace firevision::sensors;
    using namespace firevision::digital_twin;

    time::SimulationClock wall_clk("p44-wall", 14000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p44-mono", 14000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    FireBehaviourPredictor predictor(FirePredictionConfig{}, "p44-pred", &sync_tp);
    FireRenderer fire_rend("p44-fire-rend");
    const auto p_sink = predictor.register_sink_scoped(&fire_rend);

    fire_rend.set_room_geometry(
        {101U, 1U, 10U, 0.0, {{0.0, 0.0}, {6.0, 0.0}, {6.0, 6.0}, {0.0, 6.0}}});
    fire_rend.set_room_geometry(
        {102U, 1U, 10U, 0.0, {{6.0, 0.0}, {12.0, 0.0}, {12.0, 6.0}, {6.0, 6.0}}});
    fire_rend.upsert_fire_barrier({1U, 1U, {6.0, 0.0}, {6.0, 6.0}, true, 12.0});
    fire_rend.upsert_ventilation_flow({1U, 1U, {3.0, 3.0, 2.2}, {1.2, 0.2, 0.1}});

    FirePredictionInput in;
    in.building_id = domain::ids::BuildingId(1U);
    in.predicted_at = mono_clk.now();

    CompartmentFireInput r1;
    r1.room_id = domain::ids::RoomId(101U);
    r1.floor_id = domain::ids::FloorId(1U);
    r1.zone_id = domain::ids::ZoneId(10U);
    r1.label = "OriginRoom";
    r1.floor_area_sqm = 36.0;
    r1.ceiling_height_m = 3.0;
    r1.material_class = FireMaterialClass::HighFuelLoad;
    r1.initial_temperature_k = 720.0;
    r1.initial_smoke_density = 1.9;
    r1.initial_heat_flux_kw_m2 = 22.0;
    r1.initial_fire_probability = 0.98;

    CompartmentFireInput r2;
    r2.room_id = domain::ids::RoomId(102U);
    r2.floor_id = domain::ids::FloorId(1U);
    r2.zone_id = domain::ids::ZoneId(10U);
    r2.label = "AdjacentCorridor";
    r2.floor_area_sqm = 36.0;
    r2.ceiling_height_m = 3.0;
    r2.material_class = FireMaterialClass::StandardCommercial;
    r2.initial_temperature_k = 310.0;
    r2.initial_smoke_density = 0.2;

    in.compartments = {r1, r2};
    OpeningVentilationInput op;
    op.link_id = 1U;
    op.from_room_id = domain::ids::RoomId(101U);
    op.to_room_id = domain::ids::RoomId(102U);
    op.is_door = true;
    op.width_m = 1.8;
    op.height_m = 2.1;
    op.is_open = true;
    op.distance_m = 3.0;
    in.openings.push_back(op);

    FV_ASSERT(predictor.predict_and_notify(in).ok());

    // Inspect 10s, 30s, 1m, 5m horizon overlays
    fire_rend.set_horizon(PredictionHorizon::TenSeconds);
    const auto f10 = fire_rend.build_frame(mono_clk.now(), 0.1);
    FV_ASSERT(f10.cells.size() == 2U);
    FV_ASSERT(!f10.thermal_meshes.empty() && !f10.smoke_meshes.empty());
    FV_ASSERT(!f10.airflow_lines.empty() && !f10.barrier_lines.empty());
    FV_ASSERT(!f10.spread_contour_lines.empty());
    FV_ASSERT(f10.thermal_meshes[0].vertices[0].color.a <= 0.45f);
    FV_ASSERT(f10.smoke_meshes[0].vertices[0].color.a <= 0.45f);

    fire_rend.set_horizon(PredictionHorizon::FiveMinutes);
    const auto f5m = fire_rend.build_frame(mono_clk.now(), 0.5);
    FV_ASSERT(f5m.active_horizon == PredictionHorizon::FiveMinutes);
    FV_ASSERT(f5m.flashover_count >= 1U || f5m.backdraft_count >= 1U);
    FV_ASSERT(!f5m.warning_beacons.empty());

    // 4-thread concurrent update + frame assembly stress
    std::atomic<int> errs{0};
    std::vector<std::thread> workers;
    for (int t = 0; t < 4; ++t) {
        workers.emplace_back([&, t]() {
            for (int i = 0; i < 40; ++i) {
                if (t == 0 && !predictor.predict_and_notify(in).ok()) {
                    errs.fetch_add(1);
                }
                const auto f = fire_rend.build_frame(
                    mono_clk.now(), static_cast<double>(i % 10) * 0.1);
                if (f.cells.size() != 2U) {
                    errs.fetch_add(1);
                }
            }
        });
    }
    for (auto& w : workers) {
        w.join();
    }
    FV_ASSERT(errs.load() == 0);

    std::printf("Phase 4.4 Fire Renderer Test Passed: cells=%zu, beacons=%zu, contours=%zu\n",
                f5m.cells.size(), f5m.warning_beacons.size(), f5m.spread_contour_lines.size());
    return 0;
}
