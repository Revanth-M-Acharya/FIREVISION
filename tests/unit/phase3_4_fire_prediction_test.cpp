#include <atomic>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

#include "firevision/building_state/bsm_fire_predictor_bridge.hpp"
#include "firevision/building_state/bsm_fusion_sink.hpp"
#include "firevision/building_state/building_importer.hpp"
#include "firevision/core/ownership.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time.hpp"
#include "test_harness.hpp"
#include "test_fixture_locator.hpp"

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::FireBehaviourPredictor>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::BsmFirePredictionBridge>);

int main() {
    using namespace firevision;
    using namespace firevision::sensors;
    using namespace firevision::building_state;

    time::SimulationClock wall_clk("p34-wall", 3000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p34-mono", 3000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    // 1. All 4 Horizons (10s, 30s, 1m, 5m) + Open Door vs Closed Fire-Rated Refuge
    {
        FireBehaviourPredictor predictor(FirePredictionConfig{}, "pred-1", &sync_tp);

        FirePredictionInput input;
        input.building_id = domain::ids::BuildingId(1U);
        input.predicted_at = mono_clk.now();

        CompartmentFireInput origin;
        origin.room_id = domain::ids::RoomId(1U);
        origin.floor_id = domain::ids::FloorId(1U);
        origin.zone_id = domain::ids::ZoneId(10U);
        origin.label = "OriginStorage";
        origin.floor_area_sqm = 24.0;
        origin.ceiling_height_m = 3.0;
        origin.material_class = FireMaterialClass::HighFuelLoad;
        origin.initial_temperature_k = 420.0;
        origin.initial_smoke_density = 0.85;
        origin.initial_fire_probability = 0.90;

        CompartmentFireInput adjacent_open;
        adjacent_open.room_id = domain::ids::RoomId(2U);
        adjacent_open.floor_id = domain::ids::FloorId(1U);
        adjacent_open.zone_id = domain::ids::ZoneId(20U);
        adjacent_open.label = "AdjacentHall";
        adjacent_open.floor_area_sqm = 20.0;
        adjacent_open.ceiling_height_m = 3.0;
        adjacent_open.material_class = FireMaterialClass::StandardCommercial;

        CompartmentFireInput refuge_isolated;
        refuge_isolated.room_id = domain::ids::RoomId(3U);
        refuge_isolated.floor_id = domain::ids::FloorId(1U);
        refuge_isolated.zone_id = domain::ids::ZoneId(30U);
        refuge_isolated.label = "PressurizedRefuge";
        refuge_isolated.floor_area_sqm = 22.0;
        refuge_isolated.ceiling_height_m = 3.0;
        refuge_isolated.material_class = FireMaterialClass::NonCombustible;
        refuge_isolated.refuge_or_stair = true;
        refuge_isolated.pressurized = true;

        input.compartments = {origin, adjacent_open, refuge_isolated};

        OpeningVentilationInput door_open;
        door_open.link_id = 1U;
        door_open.from_room_id = domain::ids::RoomId(1U);
        door_open.to_room_id = domain::ids::RoomId(2U);
        door_open.is_door = true;
        door_open.is_open = true;
        door_open.width_m = 1.2;
        door_open.height_m = 2.1;
        door_open.distance_m = 2.0;

        OpeningVentilationInput door_rated_closed;
        door_rated_closed.link_id = 2U;
        door_rated_closed.from_room_id = domain::ids::RoomId(2U);
        door_rated_closed.to_room_id = domain::ids::RoomId(3U);
        door_rated_closed.is_door = true;
        door_rated_closed.fire_rated = true;
        door_rated_closed.is_open = false;
        door_rated_closed.width_m = 1.0;
        door_rated_closed.height_m = 2.1;
        door_rated_closed.distance_m = 3.0;

        OpeningVentilationInput ext_window;
        ext_window.link_id = 3U;
        ext_window.from_room_id = domain::ids::RoomId(1U);
        ext_window.is_window = true;
        ext_window.is_exterior = true;
        ext_window.is_open = true;
        ext_window.width_m = 1.4;
        ext_window.height_m = 1.2;

        input.openings = {door_open, door_rated_closed, ext_window};

        const auto res = predictor.predict(input);
        FV_ASSERT(res.ok());
        const auto& pred = res.value();
        FV_ASSERT(pred.horizons.size() == 4U);

        const auto* h10 = pred.horizon_prediction(PredictionHorizon::TenSeconds);
        const auto* h30 = pred.horizon_prediction(PredictionHorizon::ThirtySeconds);
        const auto* h1m = pred.horizon_prediction(PredictionHorizon::OneMinute);
        const auto* h5m = pred.horizon_prediction(PredictionHorizon::FiveMinutes);
        FV_ASSERT(h10 != nullptr && h30 != nullptr && h1m != nullptr && h5m != nullptr);
        FV_ASSERT(h10->horizon_s == 10.0);
        FV_ASSERT(h30->horizon_s == 30.0);
        FV_ASSERT(h1m->horizon_s == 60.0);
        FV_ASSERT(h5m->horizon_s == 300.0);

        const auto* orig_10 = h10->find_room(domain::ids::RoomId(1U));
        const auto* orig_5m = h5m->find_room(domain::ids::RoomId(1U));
        FV_ASSERT(orig_10 != nullptr && orig_5m != nullptr);
        FV_ASSERT(orig_5m->predicted_temperature_k > orig_10->predicted_temperature_k);
        FV_ASSERT(orig_5m->temperature_growth_k > 100.0);
        FV_ASSERT(orig_5m->arrival_time_s.has_value() && *orig_5m->arrival_time_s == 0.0);

        // Adjacent room connected via open door becomes affected cleanly within 5m
        const auto* adj_5m = h5m->find_room(domain::ids::RoomId(2U));
        FV_ASSERT(adj_5m != nullptr);
        FV_ASSERT(adj_5m->affected);
        FV_ASSERT(adj_5m->predicted_smoke_density > 0.15);
        FV_ASSERT(adj_5m->arrival_time_s.has_value());

        // Pressurized fire-rated refuge stays a safe zone across 5 minutes
        const auto* ref_5m = h5m->find_room(domain::ids::RoomId(3U));
        FV_ASSERT(ref_5m != nullptr);
        FV_ASSERT(ref_5m->safe_for_occupancy);
        FV_ASSERT(ref_5m->zone_kind == RoomPredictionZoneKind::RefugeProtected);
        FV_ASSERT(!h5m->risk_zones.empty());
        FV_ASSERT(!h5m->safe_zones.empty());
        FV_ASSERT(h5m->safe_zones[0].zone_id == domain::ids::ZoneId(30U));
    }

    // 2. Materials & Sprinkler Suppression Comparison
    {
        FireBehaviourPredictor predictor(FirePredictionConfig{}, "pred-2", &sync_tp);
        auto run_single = [&](FireMaterialClass mat, bool sprinkler) {
            FirePredictionInput in;
            in.building_id = domain::ids::BuildingId(2U);
            CompartmentFireInput c;
            c.room_id = domain::ids::RoomId(10U);
            c.floor_id = domain::ids::FloorId(1U);
            c.zone_id = domain::ids::ZoneId(10U);
            c.floor_area_sqm = 25.0;
            c.ceiling_height_m = 3.0;
            c.material_class = mat;
            c.initial_temperature_k = 440.0;
            c.initial_fire_probability = 0.85;
            c.sprinkler_active = sprinkler;
            in.compartments.push_back(c);
            return predictor.predict(in).value();
        };

        const auto haz = run_single(FireMaterialClass::HazardousFuel, false);
        const auto ret = run_single(FireMaterialClass::FireRetardant, false);
        const auto haz_spk = run_single(FireMaterialClass::HazardousFuel, true);

        const auto* haz_1m = haz.horizon_prediction(PredictionHorizon::OneMinute);
        const auto* ret_1m = ret.horizon_prediction(PredictionHorizon::OneMinute);
        const auto* spk_1m = haz_spk.horizon_prediction(PredictionHorizon::OneMinute);
        FV_ASSERT(haz_1m != nullptr && ret_1m != nullptr && spk_1m != nullptr);
        FV_ASSERT(haz_1m->max_temperature_k > ret_1m->max_temperature_k);
        FV_ASSERT(haz_1m->max_smoke_density > ret_1m->max_smoke_density);
        FV_ASSERT(spk_1m->max_temperature_k < haz_1m->max_temperature_k);
    }

    // 3. HVAC Smoke Propagation vs Smoke Damper Closure & Vertical Staircase Stack Effect
    {
        FireBehaviourPredictor predictor(FirePredictionConfig{}, "pred-3", &sync_tp);

        auto build_hvac_case = [&](bool damper_closed) {
            FirePredictionInput in;
            in.building_id = domain::ids::BuildingId(3U);

            CompartmentFireInput r1;
            r1.room_id = domain::ids::RoomId(1U);
            r1.floor_id = domain::ids::FloorId(1U);
            r1.zone_id = domain::ids::ZoneId(50U);
            r1.initial_temperature_k = 430.0;
            r1.initial_smoke_density = 1.8;
            r1.initial_fire_probability = 0.85;

            CompartmentFireInput r2;
            r2.room_id = domain::ids::RoomId(2U);
            r2.floor_id = domain::ids::FloorId(1U);
            r2.zone_id = domain::ids::ZoneId(50U);

            CompartmentFireInput r3_upstairs;
            r3_upstairs.room_id = domain::ids::RoomId(3U);
            r3_upstairs.floor_id = domain::ids::FloorId(2U);
            r3_upstairs.zone_id = domain::ids::ZoneId(51U);

            in.compartments = {r1, r2, r3_upstairs};

            OpeningVentilationInput stair_up;
            stair_up.link_id = 11U;
            stair_up.from_room_id = domain::ids::RoomId(1U);
            stair_up.to_room_id = domain::ids::RoomId(3U);
            stair_up.is_stair_vertical = true;
            stair_up.is_open = true;
            stair_up.width_m = 1.4;
            stair_up.height_m = 2.4;
            stair_up.distance_m = 3.5;
            in.openings.push_back(stair_up);

            HvacFlowInput hvac;
            hvac.hvac_id = 1U;
            hvac.floor_id = domain::ids::FloorId(1U);
            hvac.zone_id = domain::ids::ZoneId(50U);
            hvac.airflow_m3_per_h = 8000.0;
            hvac.smoke_damper_closed = damper_closed;
            in.hvac_units.push_back(hvac);
            return predictor.predict(in).value();
        };

        const auto hvac_open = build_hvac_case(false);
        const auto hvac_shut = build_hvac_case(true);
        const auto* open_5m = hvac_open.horizon_prediction(PredictionHorizon::FiveMinutes);
        const auto* shut_5m = hvac_shut.horizon_prediction(PredictionHorizon::FiveMinutes);
        FV_ASSERT(open_5m != nullptr && shut_5m != nullptr);

        // Room 2 only connected via shared HVAC ducting sees elevated smoke when damper is open, zero when shut
        const auto* r2_open = open_5m->find_room(domain::ids::RoomId(2U));
        const auto* r2_shut = shut_5m->find_room(domain::ids::RoomId(2U));
        FV_ASSERT(r2_open != nullptr && r2_shut != nullptr);
        FV_ASSERT(r2_open->predicted_smoke_density > 0.20);
        FV_ASSERT(r2_shut->predicted_smoke_density < 1e-6);

        // Upstairs room via open vertical stair sees heat + smoke spread
        const auto* up_5m = shut_5m->find_room(domain::ids::RoomId(3U));
        FV_ASSERT(up_5m != nullptr);
        FV_ASSERT(up_5m->affected);
        FV_ASSERT(up_5m->predicted_smoke_density > 0.25);
    }

    // 4. Full End-to-End Pipeline: Sensors -> EventBus -> Fusion -> WorldStateManager -> FirePredictor + Codec
    {
        const std::string fixture_path = tests::locate_fixture("synthetic_building_v1.json");
        const BuildingImporter importer(&sync_tp);
        const auto mgr_res = importer.import_into_world_manager(
            fixture_path, time::Duration::from_seconds(60), sync_tp, nullptr);
        FV_ASSERT(mgr_res.ok());
        auto& world_mgr = *mgr_res.value();

        SensorEventBus bus(SensorEventBusConfig{}, &sync_tp);
        UniversalSensorBusPublisher pub(bus, "p34-pub");
        SensorFrameworkConfig fw_cfg;
        fw_cfg.auto_activate_on_register = true;
        UniversalSensorManager sensor_mgr(fw_cfg, sync_tp, &pub);

        SensorFusionEngine fusion(FusionEngineConfig{}, "p34-fusion", &sync_tp);
        BsmFusionSink bsm_fusion_sink(world_mgr, "p34-bsm-fusion", 0.55);
        FireBehaviourPredictor predictor(FirePredictionConfig{}, "p34-predictor", &sync_tp);
        BsmFirePredictionBridge bridge(world_mgr, predictor, "p34-bridge", false);

        std::atomic<std::size_t> pred_notifications{0U};
        const auto p_sink = predictor.register_sink_fn(
            "pred-observer", [&](const FirePredictionResult&) {
                pred_notifications.fetch_add(1U, std::memory_order_relaxed);
                return core::Status::success();
            });
        const auto f_sink_1 = fusion.register_sink_scoped(&bsm_fusion_sink);
        const auto f_sink_2 = fusion.register_sink_scoped(&bridge);
        const auto bus_sub = bus.subscribe_scoped(SensorEventFilter{}, &fusion);

        auto provision = [&](std::uint64_t sid, UniversalSensorType t) {
            SensorCreationSpec spec;
            spec.id = domain::ids::SensorId(sid);
            spec.type = t;
            spec.building_mapping.building_id = domain::ids::BuildingId(901U);
            spec.building_mapping.floor_id = domain::ids::FloorId(1U);
            spec.building_mapping.zone_id = domain::ids::ZoneId(10U);
            spec.building_mapping.room_id = domain::ids::RoomId(101U);
            spec.location.position = {3.0, 4.0, 2.5};
            const auto caps = default_capabilities_for(t);
            spec.calibration.calibration_id = "cal-p34-v1";
            spec.calibration.calibrated = true;
            spec.calibration.min_valid_value = caps.default_min_value;
            spec.calibration.max_valid_value = caps.default_max_value;
            spec.calibration.calibrated_at = mono_clk.now();
            spec.calibration.expires_at =
                time::Timestamp(mono_clk.now().nanoseconds() + 3600000000000ULL,
                                time::ClockDomain::Steady);
            FV_ASSERT(sensor_mgr.provision_sensor(spec).ok());
        };
        provision(8001U, UniversalSensorType::Smoke);
        provision(8002U, UniversalSensorType::Temperature);
        provision(8003U, UniversalSensorType::Flame);

        wall_clk.advance_by(time::Duration::from_milliseconds(40));
        mono_clk.advance_by(time::Duration::from_milliseconds(40));
        const auto ts = mono_clk.now();

        auto send_s = [&](std::uint64_t sid, double val, bool bin) {
            SensorSample s;
            s.sensor_id = domain::ids::SensorId(sid);
            s.sequence = 1U;
            s.raw_value = val;
            s.binary_state = bin;
            s.confidence = 0.96;
            s.event_time = ts;
            FV_ASSERT(sensor_mgr.ingest_sample(s).ok());
        };
        send_s(8001U, 2.0, false);
        send_s(8002U, 450.0, false);
        send_s(8003U, 1.0, true);

        FV_ASSERT(bus.dispatch_pending() == 6U);

        bridge.set_room_material(domain::ids::RoomId(101U), FireMaterialClass::HighFuelLoad);
        const auto p_res = bridge.predict_now();
        FV_ASSERT(p_res.ok());
        const auto& pred = p_res.value();
        FV_ASSERT(pred.horizons.size() == 4U);
        FV_ASSERT(pred_notifications.load() == 1U);
        FV_ASSERT(bridge.predictions_triggered() == 1U);

        const auto* h5 = pred.horizon_prediction(PredictionHorizon::FiveMinutes);
        FV_ASSERT(h5 != nullptr);
        FV_ASSERT(h5->affected_rooms >= 1U);
        FV_ASSERT(h5->max_temperature_k > 450.0);

        // Codec serialization roundtrip + checksum tampering + JSON summary
        auto encoded = FirePredictionBinaryCodec::serialize_result(pred);
        const auto decoded = FirePredictionBinaryCodec::deserialize_result(encoded);
        FV_ASSERT(decoded.ok());
        FV_ASSERT(decoded.value() == pred);

        encoded[encoded.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!FirePredictionBinaryCodec::deserialize_result(encoded).ok());

        const std::string json = FirePredictionBinaryCodec::to_json(pred);
        FV_ASSERT(json.find("\"5m\"") != std::string::npos);
        FV_ASSERT(json.find("\"affected_rooms\"") != std::string::npos);
    }

    // 5. Multithreaded Stress & Latency Telemetry
    {
        FireBehaviourPredictor predictor(FirePredictionConfig{}, "mt-predictor", nullptr);
        FirePredictionInput in;
        in.building_id = domain::ids::BuildingId(99U);
        for (std::uint64_t r = 1U; r <= 12U; ++r) {
            CompartmentFireInput c;
            c.room_id = domain::ids::RoomId(r);
            c.floor_id = domain::ids::FloorId((r - 1U) / 4U + 1U);
            c.zone_id = domain::ids::ZoneId(r);
            c.floor_area_sqm = 25.0;
            c.ceiling_height_m = 3.0;
            c.material_class = FireMaterialClass::StandardCommercial;
            if (r == 1U) {
                c.initial_temperature_k = 440.0;
                c.initial_smoke_density = 1.2;
                c.initial_fire_probability = 0.90;
            }
            in.compartments.push_back(c);
            if (r > 1U) {
                OpeningVentilationInput op;
                op.link_id = r;
                op.from_room_id = domain::ids::RoomId(r - 1U);
                op.to_room_id = domain::ids::RoomId(r);
                op.is_door = true;
                op.is_open = true;
                in.openings.push_back(op);
            }
        }

        std::vector<std::thread> workers;
        for (int t = 0; t < 4; ++t) {
            workers.emplace_back([&]() {
                for (int i = 0; i < 25; ++i) {
                    const auto res = predictor.predict(in);
                    FV_ASSERT(res.ok());
                    FV_ASSERT(res.value().horizons.size() == 4U);
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
        const auto m = predictor.metrics();
        FV_ASSERT(m.predictions_computed == 100U);
        FV_ASSERT(m.total_rooms_simulated == 1200U);
        std::printf("Phase 3.4 Fire Prediction Test Passed: predictions=%llu, rooms=%llu, "
                    "avg_latency_ns=%.1f\n",
                    static_cast<unsigned long long>(m.predictions_computed),
                    static_cast<unsigned long long>(m.total_rooms_simulated),
                    m.average_prediction_latency_ns());
    }

    return 0;
}
