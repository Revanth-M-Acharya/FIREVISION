#include <atomic>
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

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::AiRiskAssessmentEngine>);

int main() {
    using namespace firevision;
    using namespace firevision::sensors;
    using namespace firevision::building_state;

    time::SimulationClock wall_clk("p37-wall", 6000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p37-mono", 6000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    const auto b_id = domain::ids::BuildingId(901U);
    const auto f_id = domain::ids::FloorId(1U);
    const auto z_id = domain::ids::ZoneId(10U);

    // 1. Tactical Inference, Medical Risk, Resource Pool Contention & Command Suggestions
    {
        HazardEngine haz_engine(HazardEngineConfig{}, "p37-haz", &sync_tp);
        AiRiskAssessmentEngine risk_engine(AiRiskEngineConfig{}, "p37-ai-risk", &sync_tp);

        const auto ts = mono_clk.now();

        RoomHazardInput r1_in;
        r1_in.building_id = b_id;
        r1_in.floor_id = f_id;
        r1_in.zone_id = domain::ids::ZoneId(1U);
        r1_in.room_id = domain::ids::RoomId(1U);
        r1_in.label = "ICU-Ward-1";
        r1_in.temperature_k = 490.0;
        r1_in.smoke_density = 1.4;
        r1_in.co_ppm = 350.0;
        r1_in.occupant_count = 4U;
        r1_in.vulnerable_occupants = 2U;
        r1_in.stalled_or_trapped = 2U;

        RoomHazardInput r2_in;
        r2_in.building_id = b_id;
        r2_in.floor_id = f_id;
        r2_in.zone_id = domain::ids::ZoneId(2U);
        r2_in.room_id = domain::ids::RoomId(2U);
        r2_in.label = "Boiler-Gas";
        r2_in.material_class = FireMaterialClass::HazardousFuel;
        r2_in.gas_ppm = 3200.0;
        r2_in.pressure_delta_pa = 3000.0;
        r2_in.temperature_k = 400.0;

        RoomHazardInput r3_in;
        r3_in.building_id = b_id;
        r3_in.floor_id = f_id;
        r3_in.zone_id = domain::ids::ZoneId(3U);
        r3_in.room_id = domain::ids::RoomId(3U);
        r3_in.label = "Transformer-Vault";
        r3_in.water_flow_l_per_min = 380.0;
        r3_in.water_depth_m = 0.40;
        r3_in.electrical_power_w = 60000.0;
        r3_in.power_faulted = true;

        RoomHazardInput r4_in;
        r4_in.building_id = b_id;
        r4_in.floor_id = f_id;
        r4_in.zone_id = domain::ids::ZoneId(4U);
        r4_in.room_id = domain::ids::RoomId(4U);
        r4_in.label = "North-Stair-Safe";

        const auto hsnap =
            haz_engine.evaluate_building(b_id, {r1_in, r2_in, r3_in, r4_in}, ts).value();

        OccupancyIntelligenceSnapshot occ;
        occ.captured_at = ts;
        TrackedEntityRecord p_rec;
        p_rec.track_id = 1U;
        p_rec.role = TrackedPersonRole::Patient;
        p_rec.group_count = 2U;
        p_rec.floor_id = f_id;
        p_rec.room_id = domain::ids::RoomId(1U);
        p_rec.movement_state = MovementState::Trapped;
        TrackedEntityRecord v_rec;
        v_rec.track_id = 2U;
        v_rec.role = TrackedPersonRole::Visitor;
        v_rec.group_count = 2U;
        v_rec.floor_id = f_id;
        v_rec.room_id = domain::ids::RoomId(1U);
        v_rec.movement_state = MovementState::Stalled;
        occ.tracks = {p_rec, v_rec};

        // Test scarce resource pool to trigger shortfall + mutual aid command
        AvailableResourcePool tight_pool;
        tight_pool.fire_engine_crews = 1U;
        tight_pool.rescue_squads = 1U;
        tight_pool.medical_emt_units = 1U;
        tight_pool.hazmat_units = 1U;
        tight_pool.utility_techs = 1U;
        tight_pool.drone_units = 1U;

        const auto a_res = risk_engine.assess(hsnap, std::nullopt, occ, tight_pool);
        FV_ASSERT(a_res.ok());
        const auto& ra = a_res.value();

        FV_ASSERT(ra.severity >= IncidentSeverityClass::MajorEmergency);
        FV_ASSERT(ra.priority == TacticalPriorityTier::CriticalLifeSafety);
        FV_ASSERT(ra.threat_level >= ThreatLevel::Severe);
        FV_ASSERT(ra.overall_medical_risk > 0.70);
        FV_ASSERT(ra.total_people_at_risk == 4U);
        FV_ASSERT(ra.vulnerable_people_at_risk == 2U);

        const auto* r1 = ra.find_room(domain::ids::RoomId(1U));
        const auto* r2 = ra.find_room(domain::ids::RoomId(2U));
        const auto* r3 = ra.find_room(domain::ids::RoomId(3U));
        const auto* r4 = ra.find_room(domain::ids::RoomId(4U));
        FV_ASSERT(r1 != nullptr && r2 != nullptr && r3 != nullptr && r4 != nullptr);

        FV_ASSERT(r1->recommended_action == RecommendedActionKind::DeploySearchAndRescue);
        FV_ASSERT(r1->priority == TacticalPriorityTier::CriticalLifeSafety);
        FV_ASSERT(r1->medical_risk.triage_level == "IMMEDIATE_MASS_CASUALTY");

        FV_ASSERT(r2->recommended_action == RecommendedActionKind::HazardousExplosionStandBack);
        FV_ASSERT(r3->recommended_action == RecommendedActionKind::IsolateElectricalAndUtilities);
        FV_ASSERT(r4->recommended_action == RecommendedActionKind::ContinueMonitoring);
        FV_ASSERT(r4->required_resources.empty());

        // Tight pool (1 EMT, 1 UtilTech) must record unmet shortfall (R1 needs 2 EMT, R2+R3 need 2 UtilTech)
        FV_ASSERT(!ra.resource_allocations.empty());
        FV_ASSERT(ra.unmet_resource_shortfalls.size() >= 2U);

        // Verify highest priority command arrives first & mutual aid command was appended
        FV_ASSERT(ra.command_suggestions.size() >= 4U);
        FV_ASSERT(ra.command_suggestions[0].priority == TacticalPriorityTier::CriticalLifeSafety);
        bool saw_mutual_aid = false;
        for (const auto& cmd : ra.command_suggestions) {
            if (cmd.command_text.find("Mutual Aid") != std::string::npos) {
                saw_mutual_aid = true;
            }
        }
        FV_ASSERT(saw_mutual_aid);
    }

    // 2. Full Pipeline Integration (Phases 3.1 -> 3.7) + FVRA Codec Serialization
    {
        const std::string fixture_path = tests::locate_fixture("synthetic_building_v1.json");
        const BuildingImporter importer(&sync_tp);
        const auto mgr_res = importer.import_into_world_manager(
            fixture_path, time::Duration::from_seconds(60), sync_tp, nullptr);
        FV_ASSERT(mgr_res.ok());
        auto& world_mgr = *mgr_res.value();

        SensorEventBus bus(SensorEventBusConfig{}, &sync_tp);
        UniversalSensorBusPublisher pub(bus, "p37-pub");
        SensorFrameworkConfig fw_cfg;
        fw_cfg.auto_activate_on_register = true;
        UniversalSensorManager sensor_mgr(fw_cfg, sync_tp, &pub);

        SensorFusionEngine fusion(FusionEngineConfig{}, "p37-fusion", &sync_tp);
        BsmFusionSink bsm_fusion(world_mgr, "p37-bsm-fusion", 0.55);

        FireBehaviourPredictor predictor(FirePredictionConfig{}, "p37-pred", &sync_tp);
        BsmFirePredictionBridge pred_bridge(world_mgr, predictor, "p37-pred-bridge", false);

        OccupancyIntelligenceEngine occ_engine(OccupancyEngineConfig{}, "p37-occ", &sync_tp);
        BsmOccupancyBridge occ_bridge(world_mgr, "p37-occ-bridge");
        (void)occ_bridge.seed_exits(occ_engine);

        HazardEngine haz_engine(HazardEngineConfig{}, "p37-haz", &sync_tp);
        BsmHazardBridge haz_bridge(world_mgr, haz_engine, "p37-haz-bridge");

        AiRiskAssessmentEngine risk_engine(AiRiskEngineConfig{}, "p37-ai-risk", &sync_tp);

        std::atomic<std::size_t> sink_hits{0U};
        const auto r_sink = risk_engine.register_sink_fn(
            "risk-observer", [&](const BuildingRiskAssessment&) {
                sink_hits.fetch_add(1U, std::memory_order_relaxed);
                return core::Status::success();
            });

        // Wire the entire chain automatically up to AiRiskAssessmentEngine
        const auto s_f1 = fusion.register_sink_scoped(&bsm_fusion);
        const auto s_f2 = fusion.register_sink_scoped(&pred_bridge);
        const auto s_f3 = fusion.register_sink_scoped(&haz_bridge);
        const auto s_f4 = fusion.register_sink_scoped(&risk_engine);
        const auto s_p1 = predictor.register_sink_scoped(&haz_bridge);
        const auto s_p2 = predictor.register_sink_scoped(&risk_engine);
        const auto s_o1 = occ_engine.register_sink_scoped(&occ_bridge);
        const auto s_o2 = occ_engine.register_sink_scoped(&haz_bridge);
        const auto s_o3 = occ_engine.register_sink_scoped(&risk_engine);
        const auto s_h1 = haz_engine.register_sink_scoped(&risk_engine);

        const auto b_sub1 = bus.subscribe_scoped(SensorEventFilter{}, &fusion);
        const auto b_sub2 = bus.subscribe_scoped(SensorEventFilter{}, &occ_engine);
        const auto b_sub3 = bus.subscribe_scoped(SensorEventFilter{}, &haz_bridge);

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
            spec.calibration.calibration_id = "cal-p37-v1";
            spec.calibration.calibrated = true;
            spec.calibration.min_valid_value = caps.default_min_value;
            spec.calibration.max_valid_value = caps.default_max_value;
            spec.calibration.calibrated_at = mono_clk.now();
            spec.calibration.expires_at =
                time::Timestamp(mono_clk.now().nanoseconds() + 3600000000000ULL,
                                time::ClockDomain::Steady);
            FV_ASSERT(sensor_mgr.provision_sensor(spec).ok());
        };
        provision(9301U, UniversalSensorType::Smoke);
        provision(9302U, UniversalSensorType::Temperature);
        provision(9303U, UniversalSensorType::Flame);

        wall_clk.advance_by(time::Duration::from_milliseconds(40));
        mono_clk.advance_by(time::Duration::from_milliseconds(40));
        const auto ts = mono_clk.now();

        auto push = [&](std::uint64_t sid, double val, bool bin) {
            SensorSample s;
            s.sensor_id = domain::ids::SensorId(sid);
            s.sequence = 1U;
            s.raw_value = val;
            s.binary_state = bin;
            s.confidence = 0.96;
            s.event_time = ts;
            FV_ASSERT(sensor_mgr.ingest_sample(s).ok());
        };
        push(9301U, 1.8, false);
        push(9302U, 480.0, false);
        push(9303U, 1.0, true);

        FV_ASSERT(bus.dispatch_pending() == 6U);

        OccupancyObservationInput dis;
        dis.track_id = 777U;
        dis.role = TrackedPersonRole::Disabled;
        dis.building_id = b_id;
        dis.floor_id = f_id;
        dis.zone_id = z_id;
        dis.room_id = domain::ids::RoomId(101U);
        dis.position = {4.0, 5.0, 0.0};
        dis.trapped_flag = true;
        dis.observed_at = ts;
        FV_ASSERT(occ_engine.ingest_observation(dis).ok());

        FV_ASSERT(pred_bridge.predict_now().ok());
        FV_ASSERT(haz_bridge.evaluate_now().ok()); // Triggers risk_engine via s_h1 sink!

        FV_ASSERT(sink_hits.load() == 1U);
        const auto latest = risk_engine.latest_assessment();
        FV_ASSERT(latest.has_value());
        FV_ASSERT(latest->priority == TacticalPriorityTier::CriticalLifeSafety);
        FV_ASSERT(!latest->command_suggestions.empty());
        FV_ASSERT(!latest->resource_allocations.empty());

        const auto* r101 = latest->find_room(domain::ids::RoomId(101U));
        FV_ASSERT(r101 != nullptr);
        FV_ASSERT(r101->recommended_action == RecommendedActionKind::DeploySearchAndRescue);

        // FVRA Binary Codec roundtrip + tamper check + JSON output
        auto encoded = AiRiskBinaryCodec::serialize_assessment(*latest);
        const auto decoded = AiRiskBinaryCodec::deserialize_assessment(encoded);
        FV_ASSERT(decoded.ok());
        FV_ASSERT(decoded.value() == *latest);

        encoded[encoded.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!AiRiskBinaryCodec::deserialize_assessment(encoded).ok());

        const std::string json = AiRiskBinaryCodec::to_json(*latest);
        FV_ASSERT(json.find("\"threat_level\"") != std::string::npos);
        FV_ASSERT(json.find("\"commands\"") != std::string::npos);
    }

    // 3. Multithreaded Stress & Latency Telemetry
    {
        HazardEngine haz(HazardEngineConfig{}, "mt-haz", nullptr);
        AiRiskAssessmentEngine risk(AiRiskEngineConfig{}, "mt-risk", nullptr);
        std::vector<RoomHazardInput> rooms;
        for (std::uint64_t r = 1U; r <= 32U; ++r) {
            RoomHazardInput in;
            in.building_id = b_id;
            in.floor_id = domain::ids::FloorId((r - 1U) / 8U + 1U);
            in.zone_id = domain::ids::ZoneId(r);
            in.room_id = domain::ids::RoomId(r);
            in.temperature_k = 310.0 + static_cast<double>(r % 8U) * 40.0;
            in.smoke_density = 0.2 * static_cast<double>(r % 6U);
            in.co_ppm = 40.0 * static_cast<double>(r % 5U);
            in.occupant_count = static_cast<std::uint32_t>(r % 4U);
            rooms.push_back(in);
        }
        const auto hsnap = haz.evaluate_building(b_id, rooms).value();

        std::vector<std::thread> workers;
        for (int t = 0; t < 4; ++t) {
            workers.emplace_back([&]() {
                for (int i = 0; i < 50; ++i) {
                    const auto res = risk.assess(hsnap);
                    FV_ASSERT(res.ok());
                    FV_ASSERT(res.value().room_risks.size() == 32U);
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
        const auto m = risk.metrics();
        FV_ASSERT(m.assessments_computed == 200U);
        FV_ASSERT(m.room_risks_inferred == 6400U);
        std::printf("Phase 3.7 AI Risk Assessment Test Passed: assessments=%llu, room_risks=%llu, "
                    "avg_latency_ns=%.1f\n",
                    static_cast<unsigned long long>(m.assessments_computed),
                    static_cast<unsigned long long>(m.room_risks_inferred),
                    m.average_latency_ns());
    }

    return 0;
}
