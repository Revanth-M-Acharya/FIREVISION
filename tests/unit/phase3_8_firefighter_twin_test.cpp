#include <atomic>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

#include "firevision/building_state/bsm_firefighter_twin_bridge.hpp"
#include "firevision/building_state/building_importer.hpp"
#include "firevision/core/ownership.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time.hpp"
#include "test_harness.hpp"
#include "test_fixture_locator.hpp"

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::FirefighterDigitalTwinEngine>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::BsmFirefighterTwinBridge>);

int main() {
    using namespace firevision;
    using namespace firevision::sensors;
    using namespace firevision::building_state;

    time::SimulationClock wall_clk("p38-wall", 7000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p38-mono", 7000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    const auto b_id = domain::ids::BuildingId(901U);
    const auto f_id = domain::ids::FloorId(1U);
    const auto z_id = domain::ids::ZoneId(10U);
    const auto r_id = domain::ids::RoomId(101U);

    // 1. Live Tracking, Vitals, Air Tank, Equipment, Thermal & Mission Assignment
    {
        FirefighterDigitalTwinEngine engine(FirefighterTwinConfig{}, "ff-twin-1", &sync_tp);
        ExitTarget exit_t{domain::ids::ExitId(501U), f_id, {6.0, 0.0, 0.0}, "MainExit", true};
        engine.add_candidate_exit(exit_t);

        const auto ff_id = domain::ids::FirefighterId(101U);
        FirefighterTelemetryInput tel;
        tel.firefighter_id = ff_id;
        tel.callsign = "Engine-1-Capt";
        tel.squad_id = "Attack-Alpha";
        tel.building_id = b_id;
        tel.floor_id = f_id;
        tel.zone_id = z_id;
        tel.room_id = r_id;
        tel.position = {2.0, 6.0, 0.0};
        tel.heart_rate_bpm = 128.0;
        tel.air_tank_pressure_bar = 270.0;
        tel.suit_outer_temp_k = 330.0;
        tel.observed_at = mono_clk.now();

        const auto r1 = engine.ingest_telemetry(tel);
        FV_ASSERT(r1.ok());

        FirefighterMissionAssignment mission;
        mission.mission_id = 55U;
        mission.mission_type = "InteriorAttack";
        mission.assigned_by = "Command-1";
        mission.target_floor_id = f_id;
        mission.target_zone_id = z_id;
        mission.target_room_id = r_id;
        mission.status = FirefighterMissionStatus::InteriorAttack;
        mission.objective_summary = "Advance hose line into Lobby";
        FV_ASSERT(engine.assign_mission(ff_id, mission, mono_clk.now()).ok());

        wall_clk.advance_by(time::Duration::from_seconds(2));
        mono_clk.advance_by(time::Duration::from_seconds(2));

        tel.position = {4.0, 6.0, 0.0};
        tel.heart_rate_bpm = 136.0;
        tel.air_tank_pressure_bar = 266.0;
        tel.observed_at = mono_clk.now();
        const auto r2 = engine.ingest_telemetry(tel);
        FV_ASSERT(r2.ok());
        const auto& st = r2.value();
        FV_ASSERT(st.speed_m_per_s > 0.8);
        FV_ASSERT(st.distance_traveled_m >= 1.9);
        FV_ASSERT(st.breadcrumb_history.size() == 2U);
        FV_ASSERT(st.mission.status == FirefighterMissionStatus::InteriorAttack);
        FV_ASSERT(st.air_tank.estimated_minutes_remaining > 20.0);
        FV_ASSERT(st.predicted_exit_eta_s.has_value() && *st.predicted_exit_eta_s > 0.0);
        FV_ASSERT(!st.recall_recommended);
        FV_ASSERT(!st.needs_rescue_rit);
        FV_ASSERT(st.safety_score > 0.60);
    }

    // 2. PASS Motionless Alarm, Low/Critical Air Recall, Flashover Strain & Comms Watchdog
    {
        FirefighterDigitalTwinEngine engine(FirefighterTwinConfig{}, "ff-twin-2", &sync_tp);
        const auto ff_id = domain::ids::FirefighterId(202U);

        FirefighterTelemetryInput tel;
        tel.firefighter_id = ff_id;
        tel.callsign = "Search-2B";
        tel.building_id = b_id;
        tel.floor_id = f_id;
        tel.zone_id = z_id;
        tel.room_id = r_id;
        tel.position = {5.0, 5.0, 0.0};
        tel.observed_at = mono_clk.now();
        FV_ASSERT(engine.ingest_telemetry(tel).ok());
        FV_ASSERT(
            engine.update_mission_status(ff_id, FirefighterMissionStatus::SearchAndRescue,
                                         mono_clk.now())
                .ok());

        // Motionless for 28s (> pass_inactivity_seconds 25s) -> Auto PASS alarm + RIT rescue
        wall_clk.advance_by(time::Duration::from_seconds(28));
        mono_clk.advance_by(time::Duration::from_seconds(28));
        tel.imu_motion_detected = false;
        tel.observed_at = mono_clk.now();
        const auto pass_res = engine.ingest_telemetry(tel);
        FV_ASSERT(pass_res.ok());
        FV_ASSERT(pass_res.value().equipment.pass_alarm_active);
        FV_ASSERT(pass_res.value().health == FirefighterBiometricHealth::PassAlarmTriggered);
        FV_ASSERT(pass_res.value().needs_rescue_rit);

        // Resume motion & test SCBA Critical Air + High Core Temp + Flashover Suit Temp
        wall_clk.advance_by(time::Duration::from_seconds(2));
        mono_clk.advance_by(time::Duration::from_seconds(2));
        tel.imu_motion_detected = true;
        tel.position = {5.5, 5.5, 0.0};
        tel.air_tank_pressure_bar = 30.0; // 10% -> vibralert critical
        tel.heart_rate_bpm = 192.0;
        tel.core_body_temp_c = 39.4;
        tel.suit_outer_temp_k = 590.0;
        tel.observed_at = mono_clk.now();
        const auto crit_res = engine.ingest_telemetry(tel);
        FV_ASSERT(crit_res.ok());
        FV_ASSERT(!crit_res.value().equipment.pass_alarm_active);
        FV_ASSERT(crit_res.value().air_tank.vibralert_critical);
        FV_ASSERT(crit_res.value().thermal.exposure_zone == ThermalExposureZone::FlashoverCritical);
        FV_ASSERT(crit_res.value().recall_recommended);
        FV_ASSERT(crit_res.value().needs_rescue_rit);
        FV_ASSERT(crit_res.value().safety_score < 0.25);

        // Watchdog expiry triggers LostSignal -> RIT flag
        wall_clk.advance_by(time::Duration::from_seconds(20));
        mono_clk.advance_by(time::Duration::from_seconds(20));
        const auto w_snap = engine.evaluate_watchdog(mono_clk.now());
        const auto* ff_w = w_snap.find_firefighter(ff_id);
        FV_ASSERT(ff_w != nullptr);
        FV_ASSERT(ff_w->comms.comms_status == FirefighterCommsStatus::LostSignal);
        FV_ASSERT(ff_w->needs_rescue_rit);

        // Explicit Mayday trigger & clear
        FV_ASSERT(engine.trigger_mayday(ff_id, "Zero visibility trapped by collapse",
                                        mono_clk.now())
                      .ok());
        FV_ASSERT(engine.find_firefighter(ff_id)->comms.mayday_active);
        FV_ASSERT(engine.clear_mayday(ff_id, mono_clk.now()).ok());
        FV_ASSERT(!engine.find_firefighter(ff_id)->comms.mayday_active);
    }

    // 3. Full Integration: HazardEngine (3.6) -> FirefighterDigitalTwinEngine (3.8) -> BsmFirefighterTwinBridge -> WorldStateManager + FVFT Codec
    {
        const std::string fixture_path = tests::locate_fixture("synthetic_building_v1.json");
        const BuildingImporter importer(&sync_tp);
        const auto mgr_res = importer.import_into_world_manager(
            fixture_path, time::Duration::from_seconds(60), sync_tp, nullptr);
        FV_ASSERT(mgr_res.ok());
        auto& world_mgr = *mgr_res.value();

        HazardEngine haz_engine(HazardEngineConfig{}, "p38-haz", &sync_tp);
        FirefighterDigitalTwinEngine ff_engine(FirefighterTwinConfig{}, "p38-ff-twin", &sync_tp);
        BsmFirefighterTwinBridge bridge(world_mgr, "p38-ff-bridge");
        FV_ASSERT(bridge.seed_exits(ff_engine) >= 1U);

        std::atomic<std::size_t> sink_hits{0U};
        const auto h_guard = haz_engine.register_sink_scoped(&ff_engine);
        const auto b_guard = ff_engine.register_sink_scoped(&bridge);
        const auto c_guard = ff_engine.register_sink_fn(
            "ff-observer", [&](const SquadDigitalTwinSnapshot&) {
                sink_hits.fetch_add(1U, std::memory_order_relaxed);
                return core::Status::success();
            });

        RoomHazardInput room_haz;
        room_haz.building_id = b_id;
        room_haz.floor_id = f_id;
        room_haz.zone_id = z_id;
        room_haz.room_id = r_id;
        room_haz.temperature_k = 590.0;
        room_haz.heat_flux_kw_m2 = 16.0;
        FV_ASSERT(haz_engine.evaluate_building(b_id, {room_haz}, mono_clk.now()).ok());

        FirefighterTelemetryInput tel;
        tel.firefighter_id = domain::ids::FirefighterId(303U);
        tel.callsign = "Truck-9-Lead";
        tel.building_id = b_id;
        tel.floor_id = f_id;
        tel.zone_id = z_id;
        tel.room_id = r_id;
        tel.position = {4.0, 5.0, 0.0};
        tel.heart_rate_bpm = 178.0;
        tel.air_tank_pressure_bar = 65.0; // ~21.7% Low Air recall
        tel.observed_at = mono_clk.now();
        FV_ASSERT(ff_engine.ingest_telemetry(tel).ok());

        FV_ASSERT(sink_hits.load() == 1U);
        FV_ASSERT(bridge.synced_count() >= 1U);
        FV_ASSERT(bridge.failed_count() == 0U);

        const auto wsnap = world_mgr.snapshot();
        FV_ASSERT(wsnap.dynamic_state.firefighters.size() == 1U);
        FV_ASSERT(wsnap.dynamic_state.firefighters[0].callsign == "Truck-9-Lead");
        // High heat/low air triggers recall -> Duty status transitions cleanly to Exiting or NeedsAssistance
        FV_ASSERT(wsnap.dynamic_state.firefighters[0].duty_status ==
                      FirefighterDutyStatus::Exiting ||
                  wsnap.dynamic_state.firefighters[0].duty_status ==
                      FirefighterDutyStatus::NeedsAssistance);

        // FVFT Binary Codec roundtrip + corruption check + JSON export
        const auto sq = ff_engine.snapshot(mono_clk.now());
        auto encoded = FirefighterTwinBinaryCodec::serialize_snapshot(sq);
        const auto decoded = FirefighterTwinBinaryCodec::deserialize_snapshot(encoded);
        FV_ASSERT(decoded.ok());
        FV_ASSERT(decoded.value() == sq);

        encoded[encoded.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!FirefighterTwinBinaryCodec::deserialize_snapshot(encoded).ok());

        const std::string json = FirefighterTwinBinaryCodec::to_json(sq);
        FV_ASSERT(json.find("Truck-9-Lead") != std::string::npos);
        FV_ASSERT(json.find("\"air_pct\"") != std::string::npos);
    }

    // 4. Multithreaded Concurrent Telemetry Stress & Latency
    {
        FirefighterDigitalTwinEngine engine(FirefighterTwinConfig{}, "mt-ff", nullptr);
        constexpr int kThreads = 4;
        constexpr int kUpdates = 200;
        std::vector<std::thread> workers;
        for (int t = 0; t < kThreads; ++t) {
            workers.emplace_back([&, t]() {
                for (int i = 0; i < kUpdates; ++i) {
                    FirefighterTelemetryInput in;
                    in.firefighter_id = domain::ids::FirefighterId(
                        static_cast<std::uint64_t>(t * 10 + (i % 4) + 1));
                    in.callsign = "Sq-" + std::to_string(t);
                    in.floor_id = f_id;
                    in.position = {static_cast<double>(i) * 0.1, static_cast<double>(t), 0.0};
                    in.heart_rate_bpm = 135.0;
                    in.air_tank_pressure_bar = 240.0 - static_cast<double>(i) * 0.5;
                    in.observed_at = time::DefaultTimeProvider().steady_clock().now();
                    (void)engine.ingest_telemetry(in);
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
        const auto m = engine.metrics();
        FV_ASSERT(m.telemetry_packets_ingested == static_cast<std::uint64_t>(kThreads * kUpdates));
        FV_ASSERT(m.active_firefighters == 16U);
        std::printf("Phase 3.8 Firefighter Digital Twin Test Passed: packets=%llu, active=%zu, "
                    "avg_latency_ns=%.1f\n",
                    static_cast<unsigned long long>(m.telemetry_packets_ingested),
                    m.active_firefighters, m.average_latency_ns());
    }

    return 0;
}
