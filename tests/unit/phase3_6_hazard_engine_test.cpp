#include <atomic>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

#include "firevision/building_state/bsm_fire_predictor_bridge.hpp"
#include "firevision/building_state/bsm_fusion_sink.hpp"
#include "firevision/building_state/bsm_hazard_bridge.hpp"
#include "firevision/building_state/bsm_occupancy_bridge.hpp"
#include "firevision/building_state/building_importer.hpp"
#include "firevision/core/ownership.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time.hpp"
#include "test_harness.hpp"
#include "test_fixture_locator.hpp"

static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::HazardEngine>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::BsmHazardBridge>);

int main() {
    using namespace firevision;
    using namespace firevision::sensors;
    using namespace firevision::building_state;

    time::SimulationClock wall_clk("p36-wall", 5000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p36-mono", 5000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    const auto b_id = domain::ids::BuildingId(901U);
    const auto f_id = domain::ids::FloorId(1U);
    const auto z_id = domain::ids::ZoneId(10U);

    // 1. Verify All 13 Per-Room Scores Across Specialized Scenarios
    {
        HazardEngine engine(HazardEngineConfig{}, "haz-1", &sync_tp);
        const auto ts = mono_clk.now();

        // Scenario A: Clean Safe Refuge Room
        RoomHazardInput safe_in;
        safe_in.building_id = b_id;
        safe_in.floor_id = f_id;
        safe_in.zone_id = domain::ids::ZoneId(1U);
        safe_in.room_id = domain::ids::RoomId(1U);
        safe_in.label = "CleanRefuge";
        const auto safe_r = engine.assess_room(safe_in, ts);
        FV_ASSERT(safe_r.severity == RoomHazardSeverity::Safe);
        FV_ASSERT(safe_r.tenable);
        FV_ASSERT(safe_r.safety_score > 0.95);
        FV_ASSERT(safe_r.hazard_score < 0.05);
        FV_ASSERT(safe_r.visibility_m >= 29.0);
        FV_ASSERT(safe_r.occupancy_risk == 0.0);

        // Scenario B: High Heat, Dense Smoke, Toxic CO, Collapse/Flashover + Stalled Vulnerable Occupants
        RoomHazardInput fire_occ_in;
        fire_occ_in.building_id = b_id;
        fire_occ_in.floor_id = f_id;
        fire_occ_in.zone_id = domain::ids::ZoneId(2U);
        fire_occ_in.room_id = domain::ids::RoomId(2U);
        fire_occ_in.label = "WardBurn";
        fire_occ_in.temperature_k = 620.0;
        fire_occ_in.predicted_temperature_k = 720.0;
        fire_occ_in.smoke_density = 1.6;
        fire_occ_in.co_ppm = 480.0;
        fire_occ_in.heat_flux_kw_m2 = 16.0;
        fire_occ_in.flashover_risk = 0.80;
        fire_occ_in.fire_arrival_time_s = 15.0;
        fire_occ_in.occupant_count = 6U;
        fire_occ_in.vulnerable_occupants = 2U;
        fire_occ_in.stalled_or_trapped = 1U;
        fire_occ_in.firefighter_count = 2U;
        fire_occ_in.egress_blocked = true;
        const auto fire_r = engine.assess_room(fire_occ_in, ts);
        FV_ASSERT(!fire_r.tenable);
        FV_ASSERT(fire_r.severity >= RoomHazardSeverity::Critical);
        FV_ASSERT(fire_r.heat_score > 0.75);
        FV_ASSERT(fire_r.smoke_score > 0.90);
        FV_ASSERT(fire_r.co_score > 0.85);
        FV_ASSERT(fire_r.visibility_m < 2.5);
        FV_ASSERT(fire_r.collapse_risk > 0.60);
        FV_ASSERT(fire_r.occupancy_risk > 0.80);
        FV_ASSERT(fire_r.firefighter_risk > 0.70);
        FV_ASSERT(fire_r.hazard_score > 0.85);
        FV_ASSERT(fire_r.safety_score < 0.20);
        FV_ASSERT(fire_r.evacuation_score > 0.85);

        // Scenario C: Combustible Gas Leak + Overpressure + Thermal Driver -> Explosion Risk
        RoomHazardInput exp_in;
        exp_in.building_id = b_id;
        exp_in.floor_id = f_id;
        exp_in.zone_id = domain::ids::ZoneId(3U);
        exp_in.room_id = domain::ids::RoomId(3U);
        exp_in.label = "GasValveRoom";
        exp_in.material_class = FireMaterialClass::HazardousFuel;
        exp_in.gas_ppm = 3000.0;
        exp_in.pressure_delta_pa = 3200.0;
        exp_in.temperature_k = 390.0;
        const auto exp_r = engine.assess_room(exp_in, ts);
        FV_ASSERT(exp_r.explosion_risk > 0.75);
        FV_ASSERT(exp_r.dominant_threat == "Explosion");

        // Scenario D: Deep Water + High Live Electrical Power Fault -> Water + Electrical Risk
        RoomHazardInput elec_in;
        elec_in.building_id = b_id;
        elec_in.floor_id = f_id;
        elec_in.zone_id = domain::ids::ZoneId(4U);
        elec_in.room_id = domain::ids::RoomId(4U);
        elec_in.label = "SubstationBasement";
        elec_in.water_flow_l_per_min = 420.0;
        elec_in.water_depth_m = 0.45;
        elec_in.electrical_power_w = 50000.0;
        elec_in.power_faulted = true;
        elec_in.ups_percent = 12.0;
        const auto elec_r = engine.assess_room(elec_in, ts);
        FV_ASSERT(elec_r.water_risk > 0.85);
        FV_ASSERT(elec_r.electrical_risk > 0.80);

        const auto build_res =
            engine.evaluate_building(b_id, {safe_in, fire_occ_in, exp_in, elec_in}, ts);
        FV_ASSERT(build_res.ok());
        const auto& bsnap = build_res.value();
        FV_ASSERT(bsnap.room_assessments.size() == 4U);
        FV_ASSERT(bsnap.highest_hazard_room_id == domain::ids::RoomId(2U));
        FV_ASSERT(bsnap.highest_evacuation_room_id == domain::ids::RoomId(2U));
        FV_ASSERT(bsnap.unsafe_room_count == 3U);
        FV_ASSERT(engine.unsafe_rooms().size() == 3U);

        const auto top2 = engine.top_evacuation_priorities(2U);
        FV_ASSERT(top2.size() == 2U);
        FV_ASSERT(top2[0].room_id == domain::ids::RoomId(2U));
    }

    // 2. Full End-to-End Integration Across Phases 3.1 -> 3.2 -> 3.3 -> 3.4 -> 3.5 -> 3.6 + Codec
    {
        const std::string fixture_path = tests::locate_fixture("synthetic_building_v1.json");
        const BuildingImporter importer(&sync_tp);
        const auto mgr_res = importer.import_into_world_manager(
            fixture_path, time::Duration::from_seconds(60), sync_tp, nullptr);
        FV_ASSERT(mgr_res.ok());
        auto& world_mgr = *mgr_res.value();

        SensorEventBus bus(SensorEventBusConfig{}, &sync_tp);
        UniversalSensorBusPublisher pub(bus, "p36-pub");
        SensorFrameworkConfig fw_cfg;
        fw_cfg.auto_activate_on_register = true;
        UniversalSensorManager sensor_mgr(fw_cfg, sync_tp, &pub);

        SensorFusionEngine fusion(FusionEngineConfig{}, "p36-fusion", &sync_tp);
        BsmFusionSink bsm_fusion_sink(world_mgr, "p36-bsm-fusion", 0.55);

        FireBehaviourPredictor predictor(FirePredictionConfig{}, "p36-predictor", &sync_tp);
        BsmFirePredictionBridge pred_bridge(world_mgr, predictor, "p36-pred-bridge", false);

        OccupancyIntelligenceEngine occ_engine(OccupancyEngineConfig{}, "p36-occ", &sync_tp);
        BsmOccupancyBridge occ_bridge(world_mgr, "p36-occ-bridge");
        (void)occ_bridge.seed_exits(occ_engine);

        HazardEngine hazard_engine(HazardEngineConfig{}, "p36-hazard", &sync_tp);
        BsmHazardBridge hazard_bridge(world_mgr, hazard_engine, "p36-haz-bridge");

        std::atomic<std::size_t> haz_cb_count{0U};
        const auto h_sink = hazard_engine.register_sink_fn(
            "haz-observer", [&](const BuildingHazardSnapshot&) {
                haz_cb_count.fetch_add(1U, std::memory_order_relaxed);
                return core::Status::success();
            });

        // Wire subscribers cleanly across Phases 3.2 -> 3.3, 3.4, 3.5 -> 3.6
        const auto s_fus_1 = fusion.register_sink_scoped(&bsm_fusion_sink);
        const auto s_fus_2 = fusion.register_sink_scoped(&pred_bridge);
        const auto s_fus_3 = fusion.register_sink_scoped(&hazard_bridge);
        const auto s_pred = predictor.register_sink_scoped(&hazard_bridge);
        const auto s_occ_1 = occ_engine.register_sink_scoped(&occ_bridge);
        const auto s_occ_2 = occ_engine.register_sink_scoped(&hazard_bridge);

        const auto bus_fus = bus.subscribe_scoped(SensorEventFilter{}, &fusion);
        const auto bus_occ = bus.subscribe_scoped(SensorEventFilter{}, &occ_engine);
        const auto bus_haz = bus.subscribe_scoped(SensorEventFilter{}, &hazard_bridge);

        auto provision = [&](std::uint64_t sid, UniversalSensorType t) {
            SensorCreationSpec spec;
            spec.id = domain::ids::SensorId(sid);
            spec.type = t;
            spec.building_mapping.building_id = b_id;
            spec.building_mapping.floor_id = f_id;
            spec.building_mapping.zone_id = z_id;
            spec.building_mapping.room_id = domain::ids::RoomId(101U);
            spec.location.position = {4.0, 5.0, 2.5};
            const auto caps = default_capabilities_for(t);
            spec.calibration.calibration_id = "cal-p36-v1";
            spec.calibration.calibrated = true;
            spec.calibration.min_valid_value = caps.default_min_value;
            spec.calibration.max_valid_value = caps.default_max_value;
            spec.calibration.calibrated_at = mono_clk.now();
            spec.calibration.expires_at =
                time::Timestamp(mono_clk.now().nanoseconds() + 3600000000000ULL,
                                time::ClockDomain::Steady);
            FV_ASSERT(sensor_mgr.provision_sensor(spec).ok());
        };
        provision(9201U, UniversalSensorType::Smoke);
        provision(9202U, UniversalSensorType::Temperature);
        provision(9203U, UniversalSensorType::CO);
        provision(9204U, UniversalSensorType::Gas);
        provision(9205U, UniversalSensorType::Power);

        wall_clk.advance_by(time::Duration::from_milliseconds(50));
        mono_clk.advance_by(time::Duration::from_milliseconds(50));
        const auto ts = mono_clk.now();

        auto push = [&](std::uint64_t sid, double val) {
            SensorSample s;
            s.sensor_id = domain::ids::SensorId(sid);
            s.sequence = 1U;
            s.raw_value = val;
            s.confidence = 0.96;
            s.event_time = ts;
            FV_ASSERT(sensor_mgr.ingest_sample(s).ok());
        };
        push(9201U, 1.9);      // Dense Smoke
        push(9202U, 490.0);    // 217C Temperature
        push(9203U, 300.0);    // Toxic CO
        push(9204U, 2000.0);   // Gas near LEL
        push(9205U, 45000.0);  // High Power draw

        FV_ASSERT(bus.dispatch_pending() == 10U);

        // Add tracked Patient in Room 101 & Firefighter responding
        OccupancyObservationInput pat;
        pat.track_id = 701U;
        pat.role = TrackedPersonRole::Patient;
        pat.building_id = b_id;
        pat.floor_id = f_id;
        pat.zone_id = z_id;
        pat.room_id = domain::ids::RoomId(101U);
        pat.position = {4.0, 5.0, 0.0};
        pat.trapped_flag = true;
        pat.observed_at = ts;
        FV_ASSERT(occ_engine.ingest_observation(pat).ok());

        // Predict fire behavior & evaluate unified room hazard scores
        FV_ASSERT(pred_bridge.predict_now().ok());
        const auto haz_res = hazard_bridge.evaluate_now();
        FV_ASSERT(haz_res.ok());
        const auto& snap = haz_res.value();
        FV_ASSERT(snap.room_assessments.size() == 2U); // Rooms 101 and 102 in synthetic fixture
        FV_ASSERT(haz_cb_count.load() == 1U);
        FV_ASSERT(hazard_bridge.evaluations_triggered() == 1U);

        const auto* r101 = snap.find_room(domain::ids::RoomId(101U));
        const auto* r102 = snap.find_room(domain::ids::RoomId(102U));
        FV_ASSERT(r101 != nullptr && r102 != nullptr);
        FV_ASSERT(r101->heat_score > 0.65);
        FV_ASSERT(r101->smoke_score > 0.90);
        FV_ASSERT(r101->co_score > 0.50);
        FV_ASSERT(r101->explosion_risk > 0.55);
        FV_ASSERT(r101->occupancy_risk > 0.80);
        FV_ASSERT(r101->evacuation_score > 0.85);
        FV_ASSERT(r101->hazard_score > r102->hazard_score);
        FV_ASSERT(r101->safety_score < r102->safety_score);

        // Binary Codec roundtrip + tamper check + JSON export
        auto encoded = HazardBinaryCodec::serialize_snapshot(snap);
        const auto decoded = HazardBinaryCodec::deserialize_snapshot(encoded);
        FV_ASSERT(decoded.ok());
        FV_ASSERT(decoded.value() == snap);

        encoded[encoded.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!HazardBinaryCodec::deserialize_snapshot(encoded).ok());

        const std::string json = HazardBinaryCodec::to_json(snap);
        FV_ASSERT(json.find("\"evacuation\"") != std::string::npos);
        FV_ASSERT(json.find("\"firefighter_risk\"") != std::string::npos);
    }

    // 3. Multithreaded Stress & Latency Telemetry
    {
        HazardEngine engine(HazardEngineConfig{}, "mt-haz", nullptr);
        std::vector<RoomHazardInput> rooms;
        for (std::uint64_t r = 1U; r <= 64U; ++r) {
            RoomHazardInput in;
            in.building_id = b_id;
            in.floor_id = domain::ids::FloorId((r - 1U) / 16U + 1U);
            in.zone_id = domain::ids::ZoneId(r);
            in.room_id = domain::ids::RoomId(r);
            in.temperature_k = 300.0 + static_cast<double>(r % 10U) * 35.0;
            in.smoke_density = 0.05 * static_cast<double>(r % 8U);
            in.co_ppm = 15.0 * static_cast<double>(r % 6U);
            in.occupant_count = static_cast<std::uint32_t>(r % 5U);
            rooms.push_back(in);
        }

        std::vector<std::thread> workers;
        for (int t = 0; t < 4; ++t) {
            workers.emplace_back([&]() {
                for (int i = 0; i < 50; ++i) {
                    const auto res = engine.evaluate_building(b_id, rooms);
                    FV_ASSERT(res.ok());
                    FV_ASSERT(res.value().room_assessments.size() == 64U);
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
        const auto m = engine.metrics();
        FV_ASSERT(m.snapshots_computed == 200U);
        FV_ASSERT(m.rooms_assessed >= 12800U);
        std::printf("Phase 3.6 Hazard Engine Test Passed: snapshots=%llu, rooms=%llu, "
                    "avg_latency_ns=%.1f\n",
                    static_cast<unsigned long long>(m.snapshots_computed),
                    static_cast<unsigned long long>(m.rooms_assessed), m.average_latency_ns());
    }

    return 0;
}
