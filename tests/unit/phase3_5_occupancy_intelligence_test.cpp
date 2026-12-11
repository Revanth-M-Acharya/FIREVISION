#include <atomic>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

#include "firevision/building_state/bsm_occupancy_bridge.hpp"
#include "firevision/building_state/building_importer.hpp"
#include "firevision/core/ownership.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time.hpp"
#include "test_harness.hpp"
#include "test_fixture_locator.hpp"

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::OccupancyIntelligenceEngine>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::BsmOccupancyBridge>);

int main() {
    using namespace firevision;
    using namespace firevision::sensors;
    using namespace firevision::building_state;

    time::SimulationClock wall_clk("p35-wall", 4000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p35-mono", 4000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    const auto b_id = domain::ids::BuildingId(901U);
    const auto f_id = domain::ids::FloorId(1U);
    const auto z_id = domain::ids::ZoneId(10U);
    const auto r_id = domain::ids::RoomId(101U);

    // 1. All 8 Person Roles, Vulnerability Classification & Zone Counts
    {
        OccupancyIntelligenceEngine engine(OccupancyEngineConfig{}, "occ-1", &sync_tp);
        const auto ts = mono_clk.now();

        auto ingest_role = [&](std::uint64_t tid, TrackedPersonRole role, std::uint32_t cnt,
                               double x, double y) {
            OccupancyObservationInput obs;
            obs.track_id = tid;
            obs.role = role;
            obs.group_count = cnt;
            obs.building_id = b_id;
            obs.floor_id = f_id;
            obs.zone_id = z_id;
            obs.room_id = r_id;
            obs.position = {x, y, 0.0};
            obs.confidence = 0.94;
            obs.source_sensor_id = domain::ids::SensorId(500U);
            obs.observed_at = ts;
            return engine.ingest_observation(obs);
        };

        FV_ASSERT(ingest_role(1U, TrackedPersonRole::People, 4U, 2.0, 2.0).ok());
        FV_ASSERT(ingest_role(2U, TrackedPersonRole::Firefighter, 2U, 3.0, 3.0).ok());
        FV_ASSERT(ingest_role(3U, TrackedPersonRole::Visitor, 3U, 4.0, 4.0).ok());
        FV_ASSERT(ingest_role(4U, TrackedPersonRole::Disabled, 1U, 5.0, 5.0).ok());
        FV_ASSERT(ingest_role(5U, TrackedPersonRole::Child, 2U, 6.0, 6.0).ok());
        FV_ASSERT(ingest_role(6U, TrackedPersonRole::Patient, 1U, 7.0, 7.0).ok());
        FV_ASSERT(ingest_role(7U, TrackedPersonRole::Security, 1U, 8.0, 8.0).ok());
        FV_ASSERT(ingest_role(8U, TrackedPersonRole::Maintenance, 1U, 9.0, 9.0).ok());

        const auto snap = engine.snapshot(ts);
        FV_ASSERT(snap.total_active_occupants == 13U); // 4+3+1+2+1+1+1
        FV_ASSERT(snap.total_firefighters == 2U);
        FV_ASSERT(snap.vulnerable_count == 4U); // 1 Disabled + 2 Child + 1 Patient
        FV_ASSERT(snap.zone_summaries.size() == 1U);
        const auto& zs = snap.zone_summaries[0];
        FV_ASSERT(zs.visitors == 3U && zs.disabled == 1U && zs.children == 2U &&
                  zs.patients == 1U && zs.security == 1U && zs.maintenance == 1U &&
                  zs.firefighters == 2U);

        const auto* pat = snap.find_track(6U);
        const auto* sec = snap.find_track(7U);
        FV_ASSERT(pat != nullptr && sec != nullptr);
        FV_ASSERT(pat->requires_assistance);
        FV_ASSERT(pat->evacuation_priority_score > sec->evacuation_priority_score);
        FV_ASSERT(engine.query_by_role(TrackedPersonRole::Child).size() == 1U);
        FV_ASSERT(engine.query_by_zone(f_id, z_id).size() == 8U);
    }

    // 2. Association, Kinematics (Velocity), History, Exit Destination Inference & Trajectory Prediction
    {
        OccupancyIntelligenceEngine engine(OccupancyEngineConfig{}, "occ-2", &sync_tp);
        ExitTarget exit1;
        exit1.exit_id = domain::ids::ExitId(501U);
        exit1.floor_id = f_id;
        exit1.position = {10.0, 0.0, 0.0};
        exit1.label = "SouthExit";
        exit1.passable = true;
        engine.add_candidate_exit(exit1);

        // Anonymous detection (track_id = 0) walking at ~1.5 m/s along -y toward SouthExit (10, 0, 0)
        OccupancyObservationInput o1;
        o1.track_id = 0U;
        o1.role = TrackedPersonRole::Visitor;
        o1.building_id = b_id;
        o1.floor_id = f_id;
        o1.zone_id = z_id;
        o1.room_id = r_id;
        o1.position = {10.0, 9.0, 0.0};
        o1.observed_at = mono_clk.now();
        const auto r1 = engine.ingest_observation(o1);
        FV_ASSERT(r1.ok());
        const std::uint64_t tid = r1.value().track_id;

        wall_clk.advance_by(time::Duration::from_seconds(1));
        mono_clk.advance_by(time::Duration::from_seconds(1));

        o1.position = {10.0, 7.5, 0.0};
        o1.observed_at = mono_clk.now();
        const auto r2 = engine.ingest_observation(o1);
        FV_ASSERT(r2.ok());
        FV_ASSERT(r2.value().track_id == tid); // Associated cleanly to same track

        wall_clk.advance_by(time::Duration::from_seconds(1));
        mono_clk.advance_by(time::Duration::from_seconds(1));

        o1.position = {10.0, 6.0, 0.0};
        o1.observed_at = mono_clk.now();
        const auto r3 = engine.ingest_observation(o1);
        FV_ASSERT(r3.ok());
        const auto& tr = r3.value();
        FV_ASSERT(tr.track_id == tid);
        FV_ASSERT(tr.history.size() == 3U);
        FV_ASSERT(tr.movement_state == MovementState::Evacuating);
        FV_ASSERT(tr.velocity.vy_m_per_s < -0.5);
        FV_ASSERT(tr.speed_m_per_s > 0.5);
        FV_ASSERT(tr.distance_traveled_m > 2.5);
        FV_ASSERT(tr.destination_exit_id == domain::ids::ExitId(501U));
        FV_ASSERT(tr.estimated_eta_s.has_value() && *tr.estimated_eta_s > 0.0);
        FV_ASSERT(tr.predicted_positions.size() == 3U); // 10s, 30s, 60s
        FV_ASSERT(tr.predicted_positions[0].confidence > tr.predicted_positions[2].confidence);
        // Should reach/clamp cleanly at exit position (10, 0, 0) within 60s
        FV_ASSERT(std::abs(tr.predicted_positions[2].predicted_position.y - 0.0) < 0.5);
    }

    // 3. Stalled, Trapped, Vertical Ascending, Exited, Confidence Decay & Prune
    {
        OccupancyEngineConfig cfg;
        cfg.stall_timeout = std::chrono::milliseconds(2000);
        cfg.stale_horizon = std::chrono::milliseconds(5000);
        cfg.confidence_half_life = std::chrono::milliseconds(2000);
        OccupancyIntelligenceEngine engine(cfg, "occ-3", &sync_tp);

        OccupancyObservationInput ff;
        ff.track_id = 301U;
        ff.role = TrackedPersonRole::Firefighter;
        ff.label = "Eng-7A";
        ff.floor_id = f_id;
        ff.position = {1.0, 1.0, 0.0};
        ff.observed_at = mono_clk.now();
        FV_ASSERT(engine.ingest_observation(ff).ok());

        OccupancyObservationInput patient;
        patient.track_id = 302U;
        patient.role = TrackedPersonRole::Patient;
        patient.floor_id = f_id;
        patient.position = {4.0, 4.0, 0.0};
        patient.observed_at = mono_clk.now();
        FV_ASSERT(engine.ingest_observation(patient).ok());

        wall_clk.advance_by(time::Duration::from_seconds(3));
        mono_clk.advance_by(time::Duration::from_seconds(3));

        // Firefighter ascends stairs (+2.0 m vertically in 3s -> vz > 0.15)
        ff.position = {1.0, 1.0, 2.1};
        ff.observed_at = mono_clk.now();
        const auto ff2 = engine.ingest_observation(ff);
        FV_ASSERT(ff2.ok());
        FV_ASSERT(ff2.value().movement_state == MovementState::Ascending);

        // Patient stationary beyond 2s stall_timeout -> Stalled
        patient.observed_at = mono_clk.now();
        const auto pat2 = engine.ingest_observation(patient);
        FV_ASSERT(pat2.ok());
        FV_ASSERT(pat2.value().movement_state == MovementState::Stalled);

        // Exited track stops counting toward active occupants
        FV_ASSERT(engine.mark_exited(302U, mono_clk.now()));
        const auto s_ex = engine.snapshot(mono_clk.now());
        FV_ASSERT(s_ex.total_active_occupants == 0U);
        FV_ASSERT(s_ex.total_firefighters == 1U);

        // Advance 6s without updates -> confidence decays and prune_stale cleans up
        wall_clk.advance_by(time::Duration::from_seconds(6));
        mono_clk.advance_by(time::Duration::from_seconds(6));
        const auto s_dec = engine.snapshot(mono_clk.now());
        const auto* ff_dec = s_dec.find_track(301U);
        FV_ASSERT(ff_dec != nullptr && ff_dec->stale && ff_dec->confidence < 0.25);
        FV_ASSERT(engine.prune_stale(mono_clk.now()) == 2U);
    }

    // 4. Full End-to-End Integration: SensorManager -> EventBus -> OccupancyEngine -> BsmOccupancyBridge -> WorldStateManager + Codec
    {
        const std::string fixture_path = tests::locate_fixture("synthetic_building_v1.json");
        const BuildingImporter importer(&sync_tp);
        const auto mgr_res = importer.import_into_world_manager(
            fixture_path, time::Duration::from_seconds(60), sync_tp, nullptr);
        FV_ASSERT(mgr_res.ok());
        auto& world_mgr = *mgr_res.value();

        SensorEventBus bus(SensorEventBusConfig{}, &sync_tp);
        UniversalSensorBusPublisher pub(bus, "p35-pub");
        SensorFrameworkConfig fw_cfg;
        fw_cfg.auto_activate_on_register = true;
        UniversalSensorManager sensor_mgr(fw_cfg, sync_tp, &pub);

        OccupancyIntelligenceEngine occ_engine(OccupancyEngineConfig{}, "p35-occ", &sync_tp);
        BsmOccupancyBridge bridge(world_mgr, "p35-bsm-bridge");
        FV_ASSERT(bridge.seed_exits(occ_engine) >= 1U);
        const auto sink_guard = occ_engine.register_sink_scoped(&bridge);
        const auto bus_sub = bus.subscribe_scoped(SensorEventFilter{}, &occ_engine);

        SensorCreationSpec radar_spec;
        radar_spec.id = domain::ids::SensorId(9101U);
        radar_spec.type = UniversalSensorType::Radar;
        radar_spec.building_mapping.building_id = b_id;
        radar_spec.building_mapping.floor_id = f_id;
        radar_spec.building_mapping.zone_id = z_id;
        radar_spec.building_mapping.room_id = r_id;
        radar_spec.location.position = {5.0, 5.0, 0.0};
        const auto rcaps = default_capabilities_for(UniversalSensorType::Radar);
        radar_spec.calibration.calibration_id = "cal-p35-v1";
        radar_spec.calibration.calibrated = true;
        radar_spec.calibration.min_valid_value = rcaps.default_min_value;
        radar_spec.calibration.max_valid_value = rcaps.default_max_value;
        radar_spec.calibration.calibrated_at = mono_clk.now();
        radar_spec.calibration.expires_at =
            time::Timestamp(mono_clk.now().nanoseconds() + 3600000000000ULL,
                            time::ClockDomain::Steady);
        FV_ASSERT(sensor_mgr.provision_sensor(radar_spec).ok());

        SensorSample rs;
        rs.sensor_id = domain::ids::SensorId(9101U);
        rs.sequence = 1U;
        rs.target_count = 4U;
        rs.raw_value = 4.0;
        rs.confidence = 0.93;
        rs.event_time = mono_clk.now();
        FV_ASSERT(sensor_mgr.ingest_sample(rs).ok());
        FV_ASSERT(bus.dispatch_pending() == 2U); // SensorRegistered + SampleReceived

        // Directly add a Firefighter + Disabled person onto WorldStateManager
        wall_clk.advance_by(time::Duration::from_milliseconds(100));
        mono_clk.advance_by(time::Duration::from_milliseconds(100));

        OccupancyObservationInput ff_obs;
        ff_obs.track_id = 401U;
        ff_obs.role = TrackedPersonRole::Firefighter;
        ff_obs.label = "Ladder-4-Capt";
        ff_obs.building_id = b_id;
        ff_obs.floor_id = f_id;
        ff_obs.zone_id = z_id;
        ff_obs.room_id = r_id;
        ff_obs.position = {3.0, 2.0, 0.0};
        ff_obs.observed_at = mono_clk.now();
        FV_ASSERT(occ_engine.ingest_observation(ff_obs).ok());

        OccupancyObservationInput dis_obs;
        dis_obs.track_id = 402U;
        dis_obs.role = TrackedPersonRole::Disabled;
        dis_obs.label = "Wheelchair-Room101";
        dis_obs.building_id = b_id;
        dis_obs.floor_id = f_id;
        dis_obs.zone_id = z_id;
        dis_obs.room_id = r_id;
        dis_obs.position = {4.0, 4.0, 0.0};
        dis_obs.observed_at = mono_clk.now();
        FV_ASSERT(occ_engine.ingest_observation(dis_obs).ok());

        FV_ASSERT(bridge.occupants_synced() >= 2U);
        FV_ASSERT(bridge.firefighters_synced() >= 1U);
        FV_ASSERT(bridge.failed_count() == 0U);

        const auto wsnap = world_mgr.snapshot();
        FV_ASSERT(wsnap.dynamic_state.occupants.size() >= 2U);
        FV_ASSERT(wsnap.dynamic_state.firefighters.size() == 1U);
        FV_ASSERT(wsnap.dynamic_state.firefighters[0].callsign == "Ladder-4-Capt");
        bool saw_mobility_impaired = false;
        for (const auto& o : wsnap.dynamic_state.occupants) {
            if (o.occupant_id.value() == 402U && o.mobility_impaired) {
                saw_mobility_impaired = true;
            }
        }
        FV_ASSERT(saw_mobility_impaired);

        // Codec binary serialization + tamper check + JSON export
        const auto occ_snap = occ_engine.snapshot(mono_clk.now());
        auto encoded = OccupancyBinaryCodec::serialize_snapshot(occ_snap);
        const auto decoded = OccupancyBinaryCodec::deserialize_snapshot(encoded);
        FV_ASSERT(decoded.ok());
        FV_ASSERT(decoded.value() == occ_snap);

        encoded[encoded.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!OccupancyBinaryCodec::deserialize_snapshot(encoded).ok());

        const std::string json = OccupancyBinaryCodec::to_json(occ_snap);
        FV_ASSERT(json.find("\"total_active_occupants\"") != std::string::npos);
        FV_ASSERT(json.find("\"Firefighter\"") != std::string::npos);
    }

    // 5. Multithreaded Stress & Latency Telemetry
    {
        OccupancyIntelligenceEngine engine(OccupancyEngineConfig{}, "mt-occ", nullptr);
        std::atomic<std::size_t> notifications{0U};
        const auto guard = engine.register_sink_fn(
            "mt-occ-sink", [&](const OccupancyIntelligenceSnapshot&) {
                notifications.fetch_add(1U, std::memory_order_relaxed);
                return core::Status::success();
            });

        constexpr int kThreads = 4;
        constexpr int kUpdates = 250;
        std::vector<std::thread> workers;
        for (int t = 0; t < kThreads; ++t) {
            workers.emplace_back([&, t]() {
                const auto base_tid = static_cast<std::uint64_t>(t * 100 + 1);
                for (int i = 0; i < kUpdates; ++i) {
                    OccupancyObservationInput obs;
                    obs.track_id = base_tid + static_cast<std::uint64_t>(i % 5);
                    obs.role = (i % 4 == 0) ? TrackedPersonRole::Firefighter
                                            : TrackedPersonRole::Visitor;
                    obs.floor_id = f_id;
                    obs.zone_id = z_id;
                    obs.position = {static_cast<double>(i) * 0.2, static_cast<double>(t) * 2.0, 0.0};
                    obs.observed_at = time::DefaultTimeProvider().steady_clock().now();
                    (void)engine.ingest_observation(obs);
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
        const auto m = engine.metrics();
        FV_ASSERT(m.observations_ingested == static_cast<std::uint64_t>(kThreads * kUpdates));
        FV_ASSERT(m.sinks_notified == m.observations_ingested);
        FV_ASSERT(notifications.load() == static_cast<std::size_t>(m.observations_ingested));
        FV_ASSERT(m.active_track_count == 20U);
        std::printf("Phase 3.5 Occupancy Intelligence Test Passed: updates=%llu, tracks=%zu, "
                    "avg_latency_ns=%.1f\n",
                    static_cast<unsigned long long>(m.observations_ingested), m.active_track_count,
                    m.average_update_latency_ns());
    }

    return 0;
}
