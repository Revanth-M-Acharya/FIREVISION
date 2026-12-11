#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <sys/resource.h>
#include <thread>
#include <vector>

#include "firevision/building_state/bsm_ai_decision_bridge.hpp"
#include "firevision/building_state/bsm_fire_predictor_bridge.hpp"
#include "firevision/building_state/bsm_firefighter_twin_bridge.hpp"
#include "firevision/building_state/bsm_fusion_sink.hpp"
#include "firevision/building_state/bsm_hazard_bridge.hpp"
#include "firevision/building_state/bsm_occupancy_bridge.hpp"
#include "firevision/building_state/building_importer.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time.hpp"
#include "test_harness.hpp"
#include "test_fixture_locator.hpp"

int main() {
    using namespace firevision;
    using namespace firevision::sensors;
    using namespace firevision::building_state;

    time::SimulationClock wall_clk("p310-wall", 10000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p310-mono", 10000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    // 1. Full Closed-Loop Phase 3.1 -> 3.9 Pipeline & Long-Duration 300-Tick Emergency Simulation
    const std::string fixture = tests::locate_fixture("synthetic_building_v1.json");
    FV_ASSERT(!fixture.empty());
    const BuildingImporter importer(&sync_tp);
    const auto mgr_res = importer.import_into_world_manager(
        fixture, time::Duration::from_seconds(120), sync_tp, nullptr);
    FV_ASSERT(mgr_res.ok());
    auto& world_mgr = *mgr_res.value();

    const auto& static_m = world_mgr.static_digital_model().model();
    FV_ASSERT(!static_m.rooms.rooms.empty());
    const auto b_id = static_m.identity.id;
    const auto sample_room = static_m.rooms.rooms.front();
    const auto f_id = sample_room.floor_id;
    const auto z_id = sample_room.zone_id;
    const auto r_id = sample_room.id;

    SensorEventBus bus(SensorEventBusConfig{}, &sync_tp);
    UniversalSensorBusPublisher pub(bus, "p310-pub");
    SensorFrameworkConfig fw_cfg;
    fw_cfg.auto_activate_on_register = true;
    UniversalSensorManager sensor_mgr(fw_cfg, sync_tp, &pub);

    SensorFusionEngine fusion(FusionEngineConfig{}, "p310-fusion", &sync_tp);
    BsmFusionSink bsm_fusion(world_mgr, "p310-bsm-fusion", 0.55);

    FireBehaviourPredictor predictor(FirePredictionConfig{}, "p310-pred", &sync_tp);
    BsmFirePredictionBridge pred_bridge(world_mgr, predictor, "p310-pred-bridge", false);

    OccupancyIntelligenceEngine occ_engine(OccupancyEngineConfig{}, "p310-occ", &sync_tp);
    BsmOccupancyBridge occ_bridge(world_mgr, "p310-occ-bridge");
    FV_ASSERT(occ_bridge.seed_exits(occ_engine) >= 1U);

    HazardEngine haz_engine(HazardEngineConfig{}, "p310-haz", &sync_tp);
    BsmHazardBridge haz_bridge(world_mgr, haz_engine, "p310-haz-bridge");

    AiRiskAssessmentEngine risk_engine(AiRiskEngineConfig{}, "p310-risk", &sync_tp);
    FirefighterDigitalTwinEngine ff_engine(FirefighterTwinConfig{}, "p310-ff", &sync_tp);
    BsmFirefighterTwinBridge ff_bridge(world_mgr, "p310-ff-bridge");
    FV_ASSERT(ff_bridge.seed_exits(ff_engine) >= 1U);

    AiDecisionEngine decision_engine(AiDecisionEngineConfig{}, "p310-decision", nullptr);
    BsmAiDecisionBridge dec_bridge(world_mgr, "p310-dec-bridge");
    FV_ASSERT(dec_bridge.seed_topology(decision_engine) > 0U);

    std::atomic<std::uint64_t> decision_updates{0U};
    const auto dec_obs = decision_engine.register_sink_fn(
        "p310-observer", [&](const BuildingDecisionPlan&) {
            decision_updates.fetch_add(1U, std::memory_order_relaxed);
            return core::Status::success();
        });

    // Complete closed-loop fan-out wiring
    const auto w_f1 = fusion.register_sink_scoped(&bsm_fusion);
    const auto w_f2 = fusion.register_sink_scoped(&pred_bridge);
    const auto w_f3 = fusion.register_sink_scoped(&haz_bridge);
    const auto w_f4 = fusion.register_sink_scoped(&risk_engine);

    const auto w_p1 = predictor.register_sink_scoped(&haz_bridge);
    const auto w_p2 = predictor.register_sink_scoped(&risk_engine);
    const auto w_p3 = predictor.register_sink_scoped(&decision_engine);

    const auto w_o1 = occ_engine.register_sink_scoped(&occ_bridge);
    const auto w_o2 = occ_engine.register_sink_scoped(&haz_bridge);
    const auto w_o3 = occ_engine.register_sink_scoped(&risk_engine);
    const auto w_o4 = occ_engine.register_sink_scoped(&ff_engine);
    const auto w_o5 = occ_engine.register_sink_scoped(&decision_engine);

    const auto w_h1 = haz_engine.register_sink_scoped(&risk_engine);
    const auto w_h2 = haz_engine.register_sink_scoped(&ff_engine);
    const auto w_h3 = haz_engine.register_sink_scoped(&decision_engine);

    const auto w_r1 = risk_engine.register_sink_scoped(&decision_engine);
    const auto w_ff1 = ff_engine.register_sink_scoped(&ff_bridge);
    const auto w_ff2 = ff_engine.register_sink_scoped(&decision_engine);
    const auto w_d1 = decision_engine.register_sink_scoped(&dec_bridge);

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
        spec.building_mapping.room_id = r_id;
        spec.location.position = {4.0, 5.0, 2.5};
        const auto caps = default_capabilities_for(t);
        spec.calibration.calibration_id = "cal-p310-v1";
        spec.calibration.calibrated = true;
        spec.calibration.min_valid_value = caps.default_min_value;
        spec.calibration.max_valid_value = caps.default_max_value;
        spec.calibration.calibrated_at = mono_clk.now();
        spec.calibration.expires_at = time::Timestamp(
            mono_clk.now().nanoseconds() + 3600000000000ULL, time::ClockDomain::Steady);
        FV_ASSERT(sensor_mgr.provision_sensor(spec).ok());
    };
    provision(9501U, UniversalSensorType::Smoke);
    provision(9502U, UniversalSensorType::Temperature);
    provision(9503U, UniversalSensorType::Flame);
    provision(9504U, UniversalSensorType::CO);
    provision(9505U, UniversalSensorType::Gas);

    std::vector<double> tick_us;
    constexpr int kTicks = 300;
    tick_us.reserve(kTicks);

    std::uint64_t seq = 1U;
    bool saw_high_threat = false;
    bool saw_mayday_rit_or_withdraw = false;
    bool saw_replan = false;

    for (int tick = 0; tick < kTicks; ++tick) {
        const auto t_start = std::chrono::steady_clock::now();
        wall_clk.advance_by(time::Duration::from_milliseconds(250));
        mono_clk.advance_by(time::Duration::from_milliseconds(250));
        const auto now_ts = mono_clk.now();

        // 4 incident evolution stages:
        // [0..74] ambient -> [75..149] ignition + trapped occupant ->
        // [150..224] Mayday + low air + severe gas -> [225..299] suppression recovery
        double smoke_v = 0.04;
        double temp_k = 296.0;
        bool flame_b = false;
        double co_v = 5.0;
        double gas_v = 10.0;
        bool trapped = false;
        double ff_bar = 270.0;

        if (tick >= 75 && tick < 150) {
            smoke_v = 1.6;
            temp_k = 510.0;
            flame_b = true;
            co_v = 180.0;
            trapped = true;
            ff_bar = 220.0;
        } else if (tick >= 150 && tick < 225) {
            smoke_v = 2.4;
            temp_k = 620.0;
            flame_b = true;
            co_v = 340.0;
            gas_v = 2900.0;
            trapped = true;
            ff_bar = 55.0;
        } else if (tick >= 225) {
            smoke_v = 0.25;
            temp_k = 325.0;
            flame_b = false;
            co_v = 35.0;
            gas_v = 40.0;
            trapped = false;
            ff_bar = 260.0;
        }

        auto push_sample = [&](std::uint64_t sid, double val, bool bin) {
            SensorSample s;
            s.sensor_id = domain::ids::SensorId(sid);
            s.sequence = seq;
            s.raw_value = val;
            s.binary_state = bin;
            s.confidence = 0.95;
            s.event_time = now_ts;
            FV_ASSERT(sensor_mgr.ingest_sample(s).ok());
        };
        push_sample(9501U, smoke_v, false);
        push_sample(9502U, temp_k, false);
        push_sample(9503U, flame_b ? 1.0 : 0.0, flame_b);
        push_sample(9504U, co_v, false);
        push_sample(9505U, gas_v, false);
        ++seq;

        (void)bus.dispatch_pending();

        OccupancyObservationInput occ_in;
        occ_in.track_id = 8801U;
        occ_in.role = TrackedPersonRole::Disabled;
        occ_in.building_id = b_id;
        occ_in.floor_id = f_id;
        occ_in.zone_id = z_id;
        occ_in.room_id = r_id;
        occ_in.position = {4.0, 5.0, 0.0};
        occ_in.trapped_flag = trapped;
        occ_in.observed_at = now_ts;
        FV_ASSERT(occ_engine.ingest_observation(occ_in).ok());

        FirefighterTelemetryInput ff1;
        ff1.firefighter_id = domain::ids::FirefighterId(401U);
        ff1.callsign = "Rescue-1";
        ff1.building_id = b_id;
        ff1.floor_id = f_id;
        ff1.zone_id = z_id;
        ff1.room_id = r_id;
        ff1.position = {4.0, 5.0, 0.0};
        ff1.heart_rate_bpm = (tick >= 150 && tick < 225) ? 176.0 : 120.0;
        ff1.air_tank_pressure_bar = ff_bar;
        ff1.observed_at = now_ts;
        FV_ASSERT(ff_engine.ingest_telemetry(ff1).ok());

        FirefighterTelemetryInput ff2;
        ff2.firefighter_id = domain::ids::FirefighterId(402U);
        ff2.callsign = "RIT-2";
        ff2.building_id = b_id;
        ff2.floor_id = f_id;
        ff2.zone_id = z_id;
        ff2.room_id = r_id;
        ff2.position = {1.0, 1.0, 0.0};
        ff2.heart_rate_bpm = 105.0;
        ff2.air_tank_pressure_bar = 290.0;
        ff2.observed_at = now_ts;
        FV_ASSERT(ff_engine.ingest_telemetry(ff2).ok());

        if (tick == 150) {
            FV_ASSERT(ff_engine.trigger_mayday(
                domain::ids::FirefighterId(401U), "Flashover entrapment", now_ts).ok());
        } else if (tick == 225) {
            FV_ASSERT(ff_engine.clear_mayday(domain::ids::FirefighterId(401U), now_ts).ok());
        }

        const auto pred_res = pred_bridge.predict_now();
        FV_ASSERT(pred_res.ok());
        const auto haz_res = haz_bridge.evaluate_now();
        FV_ASSERT(haz_res.ok());

        if (const auto dplan = decision_engine.latest_plan(); dplan.has_value()) {
            if (static_cast<int>(dplan->overall_threat) >= static_cast<int>(ThreatLevel::High)) {
                saw_high_threat = true;
            }
            if (dplan->plan_revision >= 2U) {
                saw_replan = true;
            }
            if (const auto* m1 = dplan->find_mission_for(domain::ids::FirefighterId(401U))) {
                if (m1->kind == MissionOrderKind::TacticalWithdraw) {
                    saw_mayday_rit_or_withdraw = true;
                }
            }
        }

        const auto t_end = std::chrono::steady_clock::now();
        const double us =
            static_cast<double>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(t_end - t_start).count()) /
            1000.0;
        tick_us.push_back(us);
    }

    FV_ASSERT(saw_high_threat);
    FV_ASSERT(saw_mayday_rit_or_withdraw);
    FV_ASSERT(saw_replan);
    FV_ASSERT(decision_updates.load() >= static_cast<std::uint64_t>(kTicks));
    FV_ASSERT(dec_bridge.synced_count() >= static_cast<std::uint64_t>(kTicks));
    FV_ASSERT(ff_bridge.failed_count() == 0U);
    FV_ASSERT(dec_bridge.failed_count() == 0U);
    FV_ASSERT(!world_mgr.snapshot().dynamic_state.firefighters.empty());

    // 2. Verify All 7 Phase 3 Binary Codecs (Round-Trip + Checksum Tamper Rejection)
    const FusionScopeKey sk{b_id, f_id, z_id, r_id};
    const auto fus_sum = fusion.latest_summary(sk);
    FV_ASSERT(fus_sum.has_value());
    {
        auto b = FusionBinaryCodec::serialize_summary(*fus_sum);
        FV_ASSERT(FusionBinaryCodec::deserialize_summary(b).ok());
        b[b.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!FusionBinaryCodec::deserialize_summary(b).ok());
    }
    const auto pred_last = predictor.last_result();
    FV_ASSERT(pred_last.has_value());
    {
        auto b = FirePredictionBinaryCodec::serialize_result(*pred_last);
        FV_ASSERT(FirePredictionBinaryCodec::deserialize_result(b).ok());
        b[b.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!FirePredictionBinaryCodec::deserialize_result(b).ok());
    }
    {
        auto occ_snap = occ_engine.snapshot(mono_clk.now());
        auto b = OccupancyBinaryCodec::serialize_snapshot(occ_snap);
        FV_ASSERT(OccupancyBinaryCodec::deserialize_snapshot(b).ok());
        b[b.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!OccupancyBinaryCodec::deserialize_snapshot(b).ok());
    }
    const auto haz_last = haz_engine.latest_snapshot();
    FV_ASSERT(haz_last.has_value());
    {
        auto b = HazardBinaryCodec::serialize_snapshot(*haz_last);
        FV_ASSERT(HazardBinaryCodec::deserialize_snapshot(b).ok());
        b[b.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!HazardBinaryCodec::deserialize_snapshot(b).ok());
    }
    const auto risk_last = risk_engine.latest_assessment();
    FV_ASSERT(risk_last.has_value());
    {
        auto b = AiRiskBinaryCodec::serialize_assessment(*risk_last);
        FV_ASSERT(AiRiskBinaryCodec::deserialize_assessment(b).ok());
        b[b.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!AiRiskBinaryCodec::deserialize_assessment(b).ok());
    }
    {
        const auto sq_snap = ff_engine.snapshot(mono_clk.now());
        auto b = FirefighterTwinBinaryCodec::serialize_snapshot(sq_snap);
        FV_ASSERT(FirefighterTwinBinaryCodec::deserialize_snapshot(b).ok());
        b[b.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!FirefighterTwinBinaryCodec::deserialize_snapshot(b).ok());
    }
    const auto dec_last = decision_engine.latest_plan();
    FV_ASSERT(dec_last.has_value());
    {
        auto b = AiDecisionBinaryCodec::serialize_plan(*dec_last);
        FV_ASSERT(AiDecisionBinaryCodec::deserialize_plan(b).ok());
        b[b.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!AiDecisionBinaryCodec::deserialize_plan(b).ok());
    }

    // 3. Sustained Multi-Threaded Concurrent Pipeline Stress (4 threads x 100 ops = 400 concurrent cycles)
    std::atomic<int> mt_errors{0};
    constexpr int kThreads = 4;
    constexpr int kPerThread = 100;
    std::vector<std::thread> workers;
    for (int t = 0; t < kThreads; ++t) {
        workers.emplace_back([&, t]() {
            for (int i = 0; i < kPerThread; ++i) {
                const auto now_t = time::DefaultTimeProvider().steady_clock().now();
                OccupancyObservationInput oi;
                oi.track_id = static_cast<std::uint64_t>(9100 + t);
                oi.role = TrackedPersonRole::People;
                oi.building_id = b_id;
                oi.floor_id = f_id;
                oi.zone_id = z_id;
                oi.room_id = r_id;
                oi.position = {3.0 + static_cast<double>(i) * 0.02, 4.0, 0.0};
                oi.observed_at = now_t;
                if (!occ_engine.ingest_observation(oi).ok()) {
                    mt_errors.fetch_add(1);
                }
                FirefighterTelemetryInput fi;
                fi.firefighter_id = domain::ids::FirefighterId(static_cast<std::uint64_t>(500 + t));
                fi.callsign = "Stress-" + std::to_string(t);
                fi.building_id = b_id;
                fi.floor_id = f_id;
                fi.zone_id = z_id;
                fi.room_id = r_id;
                fi.position = {4.0, 5.0, 0.0};
                fi.air_tank_pressure_bar = 250.0;
                fi.observed_at = now_t;
                if (!ff_engine.ingest_telemetry(fi).ok()) {
                    mt_errors.fetch_add(1);
                }
                if (i % 10 == 0 && !haz_bridge.evaluate_now().ok()) {
                    mt_errors.fetch_add(1);
                }
            }
        });
    }
    for (auto& w : workers) {
        w.join();
    }
    FV_ASSERT(mt_errors.load() == 0);

    std::sort(tick_us.begin(), tick_us.end());
    const double p50 = tick_us[tick_us.size() / 2U];
    const double p95 = tick_us[(tick_us.size() * 95U) / 100U];
    const double p99 = tick_us[(tick_us.size() * 99U) / 100U];
    const double max_u = tick_us.back();

    struct rusage ru{};
    long max_rss = 0L;
    if (getrusage(RUSAGE_SELF, &ru) == 0) {
        max_rss = ru.ru_maxrss;
    }

    std::printf("Phase 3.10 End-to-End Verification Passed: ticks=%d, codecs=7, mt_ops=%d, "
                "p50_us=%.1f, p95_us=%.1f, p99_us=%.1f, max_us=%.1f, max_rss=%ld\n",
                kTicks, kThreads * kPerThread, p50, p95, p99, max_u, max_rss);

    return 0;
}
