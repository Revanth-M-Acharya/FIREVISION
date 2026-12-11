#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

#include "firevision/building_state/bsm_fusion_sink.hpp"
#include "firevision/building_state/building_importer.hpp"
#include "firevision/core/ownership.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time.hpp"
#include "test_harness.hpp"
#include "test_fixture_locator.hpp"

namespace {

firevision::sensors::SensorEvent make_sample_event(
    std::uint64_t id,
    firevision::sensors::UniversalSensorType type,
    firevision::domain::ids::BuildingId bld,
    firevision::domain::ids::FloorId flr,
    firevision::domain::ids::ZoneId zn,
    firevision::domain::ids::RoomId rm,
    double calibrated_value,
    bool binary_state,
    std::int64_t integer_count,
    double confidence,
    firevision::time::Timestamp ts,
    firevision::sensors::SensorHealth health = firevision::sensors::SensorHealth::Healthy,
    firevision::sensors::SensorDataQuality quality = firevision::sensors::SensorDataQuality::Good) {
    using namespace firevision::sensors;
    SensorEvent ev;
    ev.event_id = id;
    ev.sequence = id;
    ev.kind = SensorEventKind::SampleReceived;
    ev.sensor_id = firevision::domain::ids::SensorId(id);
    ev.sensor_type = type;
    ev.topic = make_sensor_topic(type, ev.kind);
    ev.building_mapping.building_id = bld;
    ev.building_mapping.floor_id = flr;
    ev.building_mapping.zone_id = zn;
    ev.building_mapping.room_id = rm;
    ev.health = health;
    ev.status = (health == SensorHealth::Faulted) ? SensorOperationalStatus::Faulted
                                                  : SensorOperationalStatus::Active;
    ev.event_time = ts;
    ev.publish_time = ts;

    SensorSample s;
    s.sensor_id = ev.sensor_id;
    s.type = type;
    s.sequence = id;
    s.payload_kind = default_capabilities_for(type).payload_kind;
    s.raw_value = calibrated_value;
    s.calibrated_value = calibrated_value;
    s.binary_state = binary_state;
    s.integer_count = integer_count;
    s.confidence = confidence;
    s.quality = quality;
    s.event_time = ts;
    s.receive_time = ts;
    ev.sample = s;
    return ev;
}

} // namespace

static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::SensorFusionEngine>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::BsmFusionSink>);

int main() {
    using namespace firevision;
    using namespace firevision::sensors;
    using namespace firevision::building_state;

    time::SimulationClock wall_clk("p33-wall", 2000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p33-mono", 2000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    const auto b_id = domain::ids::BuildingId(901U);
    const auto f_id = domain::ids::FloorId(1U);
    const auto z_id = domain::ids::ZoneId(10U);
    const auto r_id = domain::ids::RoomId(101U);
    const FusionScopeKey scope{b_id, f_id, z_id, r_id};

    // 1. Multi-Modal Fire Ignition Fusion: Smoke + Temperature + ThermalCamera + Flame + CO
    {
        SensorFusionEngine engine(FusionEngineConfig{}, "fusion-test-1", &sync_tp);
        const auto ts = mono_clk.now();

        FV_ASSERT(engine.ingest_sensor_event(
                            make_sample_event(101U, UniversalSensorType::Smoke, b_id, f_id, z_id,
                                              r_id, 1.8, false, 0, 0.94, ts))
                      .ok());
        FV_ASSERT(engine.ingest_sensor_event(
                            make_sample_event(102U, UniversalSensorType::Temperature, b_id, f_id,
                                              z_id, r_id, 460.0, false, 0, 0.96, ts))
                      .ok());
        FV_ASSERT(engine.ingest_sensor_event(
                            make_sample_event(103U, UniversalSensorType::ThermalCamera, b_id, f_id,
                                              z_id, r_id, 520.0, false, 0, 0.93, ts))
                      .ok());
        FV_ASSERT(engine.ingest_sensor_event(
                            make_sample_event(104U, UniversalSensorType::Flame, b_id, f_id, z_id,
                                              r_id, 1.0, true, 0, 0.95, ts))
                      .ok());
        const auto res = engine.ingest_sensor_event(
            make_sample_event(105U, UniversalSensorType::CO, b_id, f_id, z_id, r_id, 210.0, false,
                              0, 0.92, ts));
        FV_ASSERT(res.ok());
        const auto& sum = res.value();
        const auto* fire_assess = sum.find_hypothesis(FusionHypothesisKind::FireIgnition);
        FV_ASSERT(fire_assess != nullptr);
        FV_ASSERT(fire_assess->active);
        FV_ASSERT(fire_assess->probability > 0.90);
        FV_ASSERT(fire_assess->confidence > 0.60);
        FV_ASSERT(fire_assess->reliability > 0.65);
        FV_ASSERT(fire_assess->quality == FusionQualityLevel::High);
        FV_ASSERT(!fire_assess->false_alarm.likely_false_alarm);
        FV_ASSERT(fire_assess->false_alarm.corroborating_modalities >= 4U);
        FV_ASSERT(fire_assess->source_attributions.size() == 5U);

        double weight_sum = 0.0;
        for (const auto& sa : fire_assess->source_attributions) {
            FV_ASSERT(sa.weight > 0.0);
            weight_sum += sa.weight;
        }
        FV_ASSERT(std::abs(weight_sum - 1.0) < 1e-6);
    }

    // 2. Evacuation Need Fusion: Smoke + Door + Occupancy + Radar
    {
        SensorFusionEngine engine(FusionEngineConfig{}, "fusion-test-2", &sync_tp);
        const auto ts = mono_clk.now();

        // Scenario A: Occupied room (35 people) + Open door + Zero smoke => Low evacuation need
        FV_ASSERT(engine.ingest_sensor_event(
                            make_sample_event(201U, UniversalSensorType::Occupancy, b_id, f_id,
                                              z_id, r_id, 35.0, false, 35, 0.95, ts))
                      .ok());
        FV_ASSERT(engine.ingest_sensor_event(
                            make_sample_event(202U, UniversalSensorType::Door, b_id, f_id, z_id,
                                              r_id, 1.0, true, 0, 0.95, ts))
                      .ok());
        const auto clear_res = engine.ingest_sensor_event(
            make_sample_event(203U, UniversalSensorType::Smoke, b_id, f_id, z_id, r_id, 0.01,
                              false, 0, 0.95, ts));
        FV_ASSERT(clear_res.ok());
        FV_ASSERT(clear_res.value().occupancy_probability > 0.70);
        FV_ASSERT(clear_res.value().evacuation_need_probability < 0.25);

        // Scenario B: Dense Smoke + FireAlarm + Closed/Blocked Door + Occupied => Critical Evac Need
        wall_clk.advance_by(time::Duration::from_milliseconds(50));
        mono_clk.advance_by(time::Duration::from_milliseconds(50));
        const auto ts2 = mono_clk.now();
        FV_ASSERT(engine.ingest_sensor_event(
                            make_sample_event(203U, UniversalSensorType::Smoke, b_id, f_id, z_id,
                                              r_id, 1.4, false, 0, 0.95, ts2))
                      .ok());
        FV_ASSERT(engine.ingest_sensor_event(
                            make_sample_event(202U, UniversalSensorType::Door, b_id, f_id, z_id,
                                              r_id, 0.0, false, 0, 0.95, ts2))
                      .ok());
        const auto evac_res = engine.ingest_sensor_event(
            make_sample_event(204U, UniversalSensorType::FireAlarm, b_id, f_id, z_id, r_id, 1.0,
                              true, 0, 0.98, ts2));
        FV_ASSERT(evac_res.ok());
        const auto* evac = evac_res.value().find_hypothesis(FusionHypothesisKind::EvacuationNeed);
        FV_ASSERT(evac != nullptr);
        FV_ASSERT(evac->active);
        FV_ASSERT(evac->probability > 0.85);
        FV_ASSERT(evac->recommended_priority == events::EventPriority::Critical);
    }

    // 3. Conflict Detection, Outlier Downweighting & Conflict Strategies
    {
        auto populate_conflicted = [&](SensorFusionEngine& eng, time::Timestamp ts) {
            FV_ASSERT(eng.ingest_sensor_event(
                             make_sample_event(301U, UniversalSensorType::Smoke, b_id, f_id, z_id,
                                               r_id, 1.5, false, 0, 0.95, ts))
                          .ok());
            FV_ASSERT(eng.ingest_sensor_event(
                             make_sample_event(302U, UniversalSensorType::Temperature, b_id, f_id,
                                               z_id, r_id, 440.0, false, 0, 0.95, ts))
                          .ok());
            FV_ASSERT(eng.ingest_sensor_event(
                             make_sample_event(303U, UniversalSensorType::CO, b_id, f_id, z_id,
                                               r_id, 180.0, false, 0, 0.94, ts))
                          .ok());
            // Rogue/faulted Flame sensor falsely reading 0 / healthy disagrees sharply:
            FV_ASSERT(eng.ingest_sensor_event(
                             make_sample_event(304U, UniversalSensorType::Heat, b_id, f_id, z_id,
                                               r_id, 0.0, false, 0, 0.90, ts,
                                               SensorHealth::Faulted, SensorDataQuality::OutOfRange))
                          .ok());
        };

        const auto ts = mono_clk.now();
        FusionEngineConfig bayesian_cfg;
        bayesian_cfg.conflict_strategy = ConflictResolutionStrategy::ReliabilityWeightedBayesian;
        SensorFusionEngine bay_eng(bayesian_cfg, "bay", &sync_tp);
        populate_conflicted(bay_eng, ts);
        const auto bay_sum = bay_eng.evaluate_scope(scope, ts).value();
        const auto* bay_fire = bay_sum.find_hypothesis(FusionHypothesisKind::FireIgnition);
        FV_ASSERT(bay_fire != nullptr);
        FV_ASSERT(!bay_fire->conflict.outlier_sensor_ids.empty());
        FV_ASSERT(bay_fire->conflict.outlier_sensor_ids[0] == domain::ids::SensorId(304U));
        FV_ASSERT(bay_fire->probability > 0.75);

        // Strong healthy split (2 active vs 2 inactive) triggers has_conflict == true
        FusionEngineConfig ds_cfg;
        ds_cfg.conflict_strategy = ConflictResolutionStrategy::DempsterShaferBelief;
        SensorFusionEngine ds_eng(ds_cfg, "ds", &sync_tp);
        FV_ASSERT(ds_eng.ingest_sensor_event(
                            make_sample_event(310U, UniversalSensorType::Smoke, b_id, f_id, z_id,
                                              r_id, 1.6, false, 0, 0.95, ts))
                      .ok());
        FV_ASSERT(ds_eng.ingest_sensor_event(
                            make_sample_event(311U, UniversalSensorType::CO, b_id, f_id, z_id,
                                              r_id, 220.0, false, 0, 0.95, ts))
                      .ok());
        FV_ASSERT(ds_eng.ingest_sensor_event(
                            make_sample_event(312U, UniversalSensorType::Temperature, b_id, f_id,
                                              z_id, r_id, 294.0, false, 0, 0.95, ts))
                      .ok());
        const auto ds_res = ds_eng.ingest_sensor_event(
            make_sample_event(313U, UniversalSensorType::Flame, b_id, f_id, z_id, r_id, 0.0,
                              false, 0, 0.95, ts));
        FV_ASSERT(ds_res.ok());
        const auto* ds_fire = ds_res.value().find_hypothesis(FusionHypothesisKind::FireIgnition);
        FV_ASSERT(ds_fire != nullptr);
        FV_ASSERT(ds_fire->conflict.has_conflict);
        FV_ASSERT(ds_fire->conflict.conflict_score > 0.32);
        FV_ASSERT(!ds_fire->conflict.disagreeing_sensor_ids.empty());

        // ConservativeSafetyMax & MedianConsensus both return valid bounded results
        FusionEngineConfig max_cfg = ds_cfg;
        max_cfg.conflict_strategy = ConflictResolutionStrategy::ConservativeSafetyMax;
        ds_eng.set_config(max_cfg);
        const auto max_eval = ds_eng.evaluate_scope(scope, ts);
        FV_ASSERT(max_eval.ok());
        FV_ASSERT(max_eval.value().fire_probability >= 0.85);

        max_cfg.conflict_strategy = ConflictResolutionStrategy::MedianConsensus;
        ds_eng.set_config(max_cfg);
        const auto med_eval = ds_eng.evaluate_scope(scope, ts);
        FV_ASSERT(med_eval.ok());
        FV_ASSERT(med_eval.value().fire_probability < max_eval.value().fire_probability);
    }

    // 4. False Alarm Suppression (Steam interference & Uncorroborated Smoke Spike)
    {
        SensorFusionEngine engine(FusionEngineConfig{}, "fusion-fa", &sync_tp);
        const auto ts = mono_clk.now();

        // Isolated smoke spike + high humidity (steam) + ambient temp (294 K)
        FV_ASSERT(engine.ingest_sensor_event(
                            make_sample_event(401U, UniversalSensorType::Humidity, b_id, f_id, z_id,
                                              r_id, 91.0, false, 0, 0.95, ts))
                      .ok());
        FV_ASSERT(engine.ingest_sensor_event(
                            make_sample_event(402U, UniversalSensorType::Temperature, b_id, f_id,
                                              z_id, r_id, 294.5, false, 0, 0.95, ts))
                      .ok());
        const auto fa_res = engine.ingest_sensor_event(
            make_sample_event(403U, UniversalSensorType::Smoke, b_id, f_id, z_id, r_id, 1.3,
                              false, 0, 0.95, ts));
        FV_ASSERT(fa_res.ok());
        const auto* fire_fa = fa_res.value().find_hypothesis(FusionHypothesisKind::FireIgnition);
        FV_ASSERT(fire_fa != nullptr);
        FV_ASSERT(fire_fa->false_alarm.likely_false_alarm);
        FV_ASSERT(fire_fa->false_alarm.reason == FalseAlarmReason::SteamOrHumidityInterference);
        FV_ASSERT(!fire_fa->active);
        FV_ASSERT(fire_fa->probability <= engine.config().single_sensor_probability_cap + 1e-9);
        FV_ASSERT(fa_res.value().any_false_alarm_suppressed);

        // Smoke drops back to baseline -> TransientBurstCleared
        wall_clk.advance_by(time::Duration::from_milliseconds(100));
        mono_clk.advance_by(time::Duration::from_milliseconds(100));
        const auto clr = engine.ingest_sensor_event(
            make_sample_event(403U, UniversalSensorType::Smoke, b_id, f_id, z_id, r_id, 0.02,
                              false, 0, 0.95, mono_clk.now()));
        FV_ASSERT(clr.ok());
        const auto* fire_clr = clr.value().find_hypothesis(FusionHypothesisKind::FireIgnition);
        FV_ASSERT(fire_clr != nullptr);
        FV_ASSERT(!fire_clr->false_alarm.likely_false_alarm);
        FV_ASSERT(fire_clr->false_alarm.reason == FalseAlarmReason::TransientBurstCleared);
    }

    // 5. Missing Data Degradation, Stale Decay, Pruning & Uncertainty Bounds
    {
        FusionEngineConfig cfg;
        cfg.stale_horizon = std::chrono::milliseconds(2000);
        SensorFusionEngine engine(cfg, "fusion-missing", &sync_tp);
        const auto t0 = mono_clk.now();

        FV_ASSERT(engine.ingest_sensor_event(
                            make_sample_event(501U, UniversalSensorType::Smoke, b_id, f_id, z_id,
                                              r_id, 0.8, false, 0, 0.85, t0))
                      .ok());

        const auto sum0 = engine.evaluate_scope(scope, t0).value();
        const auto* fire0 = sum0.find_hypothesis(FusionHypothesisKind::FireIgnition);
        FV_ASSERT(fire0 != nullptr);
        FV_ASSERT(fire0->missing_data.degraded_mode);
        FV_ASSERT(fire0->missing_data.missing_ratio >= 0.70);
        FV_ASSERT(fire0->uncertainty.epistemic_uncertainty > 0.25);
        FV_ASSERT(fire0->uncertainty.credible_interval_low <= fire0->probability);
        FV_ASSERT(fire0->probability <= fire0->uncertainty.credible_interval_high);

        // Advance past stale_horizon without new samples -> stale only evidence & uncertainty jumps
        wall_clk.advance_by(time::Duration::from_milliseconds(5000));
        mono_clk.advance_by(time::Duration::from_milliseconds(5000));
        const auto t_stale = mono_clk.now();
        const auto sum_stale = engine.evaluate_scope(scope, t_stale).value();
        const auto* fire_stale = sum_stale.find_hypothesis(FusionHypothesisKind::FireIgnition);
        FV_ASSERT(fire_stale != nullptr);
        FV_ASSERT(fire_stale->missing_data.stale_sensor_count == 1U);
        FV_ASSERT(fire_stale->false_alarm.reason == FalseAlarmReason::StaleOnlyEvidence);
        FV_ASSERT(fire_stale->reliability < fire0->reliability);

        FV_ASSERT(engine.prune_stale(t_stale) == 1U);
        FV_ASSERT(!engine.evaluate_scope(scope, t_stale).ok());
    }

    // 6. Full Pipeline: UniversalSensorManager -> EventBus -> IPC -> SensorFusionEngine -> BsmFusionSink -> WorldStateManager + Codec
    {
        const std::string fixture_path = tests::locate_fixture("synthetic_building_v1.json");
        const BuildingImporter importer(&sync_tp);
        const auto mgr_res = importer.import_into_world_manager(
            fixture_path, time::Duration::from_seconds(60), sync_tp, nullptr);
        FV_ASSERT(mgr_res.ok());
        auto& world_mgr = *mgr_res.value();

        InMemorySensorIpcTransport ipc;
        SensorEventBus edge_bus(SensorEventBusConfig{}, &sync_tp);
        edge_bus.set_ipc_transport(&ipc);
        FV_ASSERT(edge_bus.add_route(
                      SensorRouteRule{"to-fusion", SensorEventFilter{}, "qnx/fusion/in", true})
                      .ok());
        UniversalSensorBusPublisher edge_pub(edge_bus, "edge-fusion-node");

        SensorFrameworkConfig fw_cfg;
        fw_cfg.auto_activate_on_register = true;
        UniversalSensorManager sensor_mgr(fw_cfg, sync_tp, &edge_pub);

        SensorEventBus twin_bus(SensorEventBusConfig{}, &sync_tp);
        twin_bus.set_ipc_transport(&ipc);

        SensorFusionEngine fusion_engine(FusionEngineConfig{}, "qnx-fusion-core", &sync_tp);
        BsmFusionSink bsm_fusion_sink(world_mgr, "bsm-fusion-adapter", 0.55);
        const auto fusion_sink_guard = fusion_engine.register_sink_scoped(&bsm_fusion_sink);
        const auto fusion_sub_guard = twin_bus.subscribe_scoped(SensorEventFilter{}, &fusion_engine);

        auto provision = [&](std::uint64_t sid, UniversalSensorType type) {
            SensorCreationSpec spec;
            spec.id = domain::ids::SensorId(sid);
            spec.type = type;
            spec.building_mapping.building_id = b_id;
            spec.building_mapping.floor_id = f_id;
            spec.building_mapping.zone_id = z_id;
            spec.building_mapping.room_id = r_id;
            spec.location.position = {3.0, 4.0, 2.5};
            const auto caps = default_capabilities_for(type);
            spec.calibration.calibration_id = "cal-p33-v1";
            spec.calibration.calibrated = true;
            spec.calibration.min_valid_value = caps.default_min_value;
            spec.calibration.max_valid_value = caps.default_max_value;
            spec.calibration.calibrated_at = mono_clk.now();
            spec.calibration.expires_at =
                time::Timestamp(mono_clk.now().nanoseconds() + 3600000000000ULL,
                                time::ClockDomain::Steady);
            FV_ASSERT(sensor_mgr.provision_sensor(spec).ok());
        };
        provision(6001U, UniversalSensorType::Smoke);
        provision(6002U, UniversalSensorType::Temperature);
        provision(6003U, UniversalSensorType::Flame);

        wall_clk.advance_by(time::Duration::from_milliseconds(30));
        mono_clk.advance_by(time::Duration::from_milliseconds(30));
        const auto t_now = mono_clk.now();

        auto push_val = [&](std::uint64_t sid, double val, bool bin) {
            SensorSample s;
            s.sensor_id = domain::ids::SensorId(sid);
            s.sequence = 1U;
            s.raw_value = val;
            s.binary_state = bin;
            s.confidence = 0.96;
            s.event_time = t_now;
            FV_ASSERT(sensor_mgr.ingest_sample(s).ok());
        };
        push_val(6001U, 2.2, false);
        push_val(6002U, 455.0, false);
        push_val(6003U, 1.0, true);

        FV_ASSERT(twin_bus.pump_ipc() == 6U);
        FV_ASSERT(twin_bus.dispatch_pending() == 6U);

        const auto latest = fusion_engine.latest_summary(scope);
        FV_ASSERT(latest.has_value());
        FV_ASSERT(latest->fire_probability > 0.85);
        FV_ASSERT(bsm_fusion_sink.applied_count() >= 3U);
        FV_ASSERT(bsm_fusion_sink.failed_count() == 0U);

        const auto wsm_snap = world_mgr.snapshot();
        FV_ASSERT(!wsm_snap.environment.hazard_regions.empty());
        bool found_inferred_zone = false;
        for (const auto& zc : wsm_snap.environment.zone_conditions) {
            if (zc.zone_id == z_id && zc.meta.epistemic == EpistemicLabel::Inferred) {
                found_inferred_zone = true;
                FV_ASSERT(zc.temperature.value() > 400.0);
                break;
            }
        }
        FV_ASSERT(found_inferred_zone);

        // Codec binary serialization + tamper check + JSON export
        auto encoded = FusionBinaryCodec::serialize_summary(*latest);
        const auto decoded = FusionBinaryCodec::deserialize_summary(encoded);
        FV_ASSERT(decoded.ok());
        FV_ASSERT(decoded.value() == *latest);

        encoded[encoded.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!FusionBinaryCodec::deserialize_summary(encoded).ok());

        const std::string json = FusionBinaryCodec::to_json(*latest);
        FV_ASSERT(json.find("\"fire_probability\"") != std::string::npos);
        FV_ASSERT(json.find("\"FireIgnition\"") != std::string::npos);
    }

    // 7. Multithreaded Async Stress & Fusion Latency Telemetry
    {
        SensorEventBus bus(SensorEventBusConfig{}, nullptr);
        SensorFusionEngine engine(FusionEngineConfig{}, "mt-fusion", nullptr);
        std::atomic<std::size_t> sink_updates{0U};
        const auto s_guard = engine.register_sink_fn(
            "mt-sink", [&](const FusionZoneSummary&) {
                sink_updates.fetch_add(1U, std::memory_order_relaxed);
                return core::Status::success();
            });
        const auto sub_guard = bus.subscribe_scoped(SensorEventFilter{}, &engine);
        bus.start_async();

        constexpr int kThreads = 4;
        constexpr int kPerThread = 400;
        std::vector<std::thread> workers;
        for (int w = 0; w < kThreads; ++w) {
            workers.emplace_back([&, w]() {
                for (int i = 0; i < kPerThread; ++i) {
                    const auto sid = static_cast<std::uint64_t>(w * 10 + (i % 4) + 1);
                    const auto t = (i % 4 == 0)
                                       ? UniversalSensorType::Smoke
                                       : (i % 4 == 1 ? UniversalSensorType::Temperature
                                                     : (i % 4 == 2 ? UniversalSensorType::CO
                                                                   : UniversalSensorType::Flame));
                    const double val = (t == UniversalSensorType::Temperature)
                                           ? 380.0
                                           : (t == UniversalSensorType::CO ? 120.0 : 1.1);
                    auto ev = make_sample_event(
                        sid, t, b_id, f_id, domain::ids::ZoneId(static_cast<std::uint64_t>(w + 1)),
                        domain::ids::RoomId(static_cast<std::uint64_t>(w + 1)), val,
                        t == UniversalSensorType::Flame, 0, 0.92,
                        time::DefaultTimeProvider().steady_clock().now());
                    ev.event_id = static_cast<std::uint64_t>(w * kPerThread + i + 1);
                    ev.sequence = static_cast<std::uint64_t>(i + 1);
                    (void)bus.publish(std::move(ev));
                }
            });
        }
        for (auto& th : workers) {
            th.join();
        }
        for (int spin = 0; spin < 400; ++spin) {
            if (bus.metrics().delivered >= static_cast<std::uint64_t>(kThreads * kPerThread)) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        bus.stop_async();

        const auto fm = engine.metrics();
        FV_ASSERT(fm.events_ingested == static_cast<std::uint64_t>(kThreads * kPerThread));
        FV_ASSERT(fm.sinks_notified == fm.events_ingested);
        FV_ASSERT(sink_updates.load() == static_cast<std::size_t>(fm.events_ingested));
        FV_ASSERT(fm.active_scopes == static_cast<std::size_t>(kThreads));
        std::printf("Phase 3.3 Sensor Fusion Test Passed: events=%llu, assessments=%llu, "
                    "avg_fusion_latency_ns=%.1f\n",
                    static_cast<unsigned long long>(fm.events_ingested),
                    static_cast<unsigned long long>(fm.assessments_computed),
                    fm.average_fusion_latency_ns());
    }

    return 0;
}
