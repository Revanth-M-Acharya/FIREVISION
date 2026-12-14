#include "firevision/building_state/bsm_digital_twin_bridge.hpp"
#include "firevision/building_state/building_importer.hpp"
#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/ownership.hpp"
#include "firevision/digital_twin/digital_twin.hpp"
#include "firevision/qnx_gateway/twin_gateway_service.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time.hpp"
#include "test_fixture_locator.hpp"
#include "test_harness.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>
#include <vector>

// Architecture Freeze Ownership & Read-Only Invariants (Section 8 & 14)
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::BuildingRenderer>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::FloorRenderer>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::RenderScheduler>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::SensorVisualizer>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::FireRenderer>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::OccupancyRenderer>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::FirefighterRenderer>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::DecisionRenderer>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::DashboardModel>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::BlackboxRecorder>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::ReplayPlayer>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::ReplayController>);
static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::qnx_gateway::TwinGatewayService>);
static_assert(firevision::digital_twin::ReplayPlayer::is_read_only());
static_assert(firevision::digital_twin::ReplayController::is_read_only());

namespace {

using namespace firevision;
using namespace firevision::building_state;
using namespace firevision::digital_twin;
using namespace firevision::qnx_gateway;
using namespace firevision::sensors;

void test_end_to_end_bsm_to_twin_scheduler_gateway_and_blackbox() {
    time::SimulationClock wall_clk("p410-wall", 20000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p410-mono", 20000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider tp(wall_clk, mono_clk);

    const std::string fixture = tests::locate_fixture("synthetic_building_v1.json");
    FV_ASSERT(!fixture.empty());
    const BuildingImporter importer(&tp);
    const auto mgr_res = importer.import_into_world_manager(
        fixture, time::Duration::from_seconds(30), tp, nullptr);
    FV_ASSERT(mgr_res.ok());
    auto& world = *mgr_res.value();

    BuildingRenderer building_renderer(&tp);
    BsmDigitalTwinBridge bridge(world, building_renderer, "p410-bridge");
    FV_ASSERT(bridge.sync_now().ok());
    FV_ASSERT(bridge.full_rebuilds() == 1U);

    // Apply live door state change so BSM version increments >= 1 and bridge syncs incrementally
    const auto& sm = world.static_digital_model().model();
    if (!sm.infrastructure.doors.empty()) {
        DoorDynamicState dds;
        dds.door_id = sm.infrastructure.doors.front().id;
        dds.status = DoorDynamicStatus::Blocked;
        dds.meta.source_id = "p410-test";
        dds.meta.provenance = ProvenanceKind::VerifiedFacilityMap;
        dds.meta.epistemic = EpistemicLabel::Known;
        dds.meta.confidence = 0.95;
        dds.meta.event_time = mono_clk.now();
        dds.meta.receive_time = mono_clk.now();
        dds.meta.evidence_id = 1U;
        FV_ASSERT(world.apply_door_update(UpdateEnvelope{"p410-test", 1U}, dds).ok());
        FV_ASSERT(bridge.sync_now().ok());
        FV_ASSERT(bridge.last_synced_bsm_version() >= 1U);
    }

    // Wire RenderScheduler with dirty coalescing & scoped frame sink
    RenderScheduler scheduler(building_renderer, 60.0, "p410-scheduler");
    std::atomic<std::size_t> sink_frames{0U};
    auto sink_guard = scheduler.register_frame_sink_scoped(
        "p410-sink", [&](const std::shared_ptr<const RenderSnapshot>& snap) {
            FV_ASSERT(snap != nullptr);
            ++sink_frames;
        });

    FV_ASSERT(scheduler.start().ok());
    FV_ASSERT(scheduler.is_running());
    scheduler.request_redraw();
    scheduler.request_redraw(); // Coalesce when pending
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    scheduler.stop();
    FV_ASSERT(!scheduler.is_running());
    FV_ASSERT(sink_frames.load() >= 1U);

    // Deterministic FVDT encode equivalence
    const auto s_a = scheduler.step_once(0.0166667);
    const auto s_b = scheduler.step_once(0.0166667);
    const auto enc_a = DigitalTwinBinaryCodec::serialize_snapshot(*s_a);
    const auto dec_a = DigitalTwinBinaryCodec::deserialize_snapshot(enc_a);
    FV_ASSERT(dec_a.ok());
    FV_ASSERT(dec_a.value().bsm_version == s_a->bsm_version);
    FV_ASSERT(s_a->bsm_version == s_b->bsm_version);

    // Wire Visualizers + Dashboard + Gateway + Blackbox + Replay
    SensorVisualizer sensor_viz;
    FireRenderer fire_viz;
    OccupancyRenderer occ_viz;
    FirefighterRenderer ff_viz;
    DecisionRenderer dec_viz;

    UniversalSensorDescriptor sd;
    sd.id = domain::ids::SensorId{701U};
    sd.type = UniversalSensorType::Smoke;
    sd.building_mapping.building_id = domain::ids::BuildingId{1U};
    sd.building_mapping.floor_id = domain::ids::FloorId{1U};
    sd.building_mapping.room_id = domain::ids::RoomId{1U};
    sd.location.position = {2.0, 2.0, 2.5};
    sensor_viz.upsert_descriptor(sd);
    const auto sf = sensor_viz.build_frame(wall_clk.now(), 0.25);

    FirePredictionResult fpred;
    HorizonSpreadPrediction hs;
    hs.horizon = PredictionHorizon::TenSeconds;
    hs.horizon_s = 10.0;
    fpred.horizons.push_back(std::move(hs));
    FV_ASSERT(fire_viz.on_fire_prediction_updated(fpred).ok());
    const auto ff = fire_viz.build_frame(wall_clk.now(), 0.25);
    FV_ASSERT(ff.active_horizon == PredictionHorizon::TenSeconds);

    DashboardModel dash("p410-dash");
    DashboardStateInputs di;
    di.render_snapshot = *s_a;
    di.sensor_frame = sf;
    di.fire_prediction = fpred;
    dash.update_from_state(di, wall_clk.now());
    const DashboardSnapshot ds = dash.snapshot();
    FV_ASSERT(ds.panels.size() == kDashboardPanelCount);

    TwinGatewayService gw(16U, "p410-gw");
    gw.publish(*s_a, ds);
    const auto pkt = gw.poll_next();
    FV_ASSERT(pkt.has_value());
    FV_ASSERT(!pkt->frame_binary.empty());
    FV_ASSERT(!pkt->dashboard_json.empty());

    // Record to Blackbox & replay deterministically in read-only mode
    BlackboxRecorder bb(BlackboxRecorderConfig{64U, 2U}, "p410-bb");
    bb.start_recording(s_a->building_id, 1000000000ULL);
    for (int i = 0; i < 4; ++i) {
        RenderSnapshot rs = *s_a;
        rs.generated_at = time::Timestamp{
            (static_cast<std::uint64_t>(i) + static_cast<std::uint64_t>(1U)) *
                static_cast<std::uint64_t>(1000000000U),
            time::ClockDomain::System};
        rs.bsm_version = static_cast<std::uint64_t>(i + 10);
        FV_ASSERT(bb.record_frame(rs, "BSM step").ok());
    }
    FV_ASSERT(bb.verify_integrity());

    ReplayPlayer player;
    FV_ASSERT(player.load_from_bytes(bb.export_journal()).ok());
    ReplayController ctrl(player, &dash);
    const auto r3 = ctrl.seek(3000000000ULL);
    FV_ASSERT(r3.ok());
    FV_ASSERT(r3.value().snapshot->bsm_version == 12U);
    FV_ASSERT(dash.is_read_only());

    OperatorCommandIntent blocked_cmd;
    blocked_cmd.intent_id = 1U;
    blocked_cmd.operator_id = "ic-lead";
    blocked_cmd.action_kind = "Isolate";
    blocked_cmd.reason = "Must fail in replay";
    blocked_cmd.operator_confirmed = true;
    const auto receipt = gw.submit_operator_intent(dash, blocked_cmd);
    FV_ASSERT(!receipt.accepted);
    FV_ASSERT(receipt.blocked_read_only);
}

void test_scale_budget_1000_sensors_500_occupants_100_firefighters() {
    BuildingRenderer renderer;
    BuildingGeometryInput geo;
    geo.building_id = 99U;
    geo.building_name = "Mega-Complex";
    geo.map_revision = 1U;
    geo.bsm_version = 1U;

    // 20 floors x 25 rooms = 500 rooms across realistic complex
    for (std::uint64_t f = 1U; f <= 20U; ++f) {
        geo.floors.push_back({f, static_cast<std::uint32_t>(f - 1U),
                              static_cast<double>(f - 1U) * 3.2, 3.2,
                              "Floor " + std::to_string(f),
                              {{0.0, 0.0}, {120.0, 0.0}, {120.0, 120.0}, {0.0, 120.0}}});
        for (std::uint64_t r = 1U; r <= 25U; ++r) {
            const std::uint64_t rid = f * 100U + r;
            const double ox = static_cast<double>((r - 1U) % 5U) * 20.0 + 2.0;
            const double oy = static_cast<double>((r - 1U) / 5U) * 20.0 + 2.0;
            geo.rooms.push_back({rid, f, "R" + std::to_string(rid), 3.0,
                                 {{ox, oy}, {ox + 16.0, oy}, {ox + 16.0, oy + 16.0}, {ox, oy + 16.0}},
                                 EpistemicVisualStatus::Known});
        }
    }
    renderer.load_building(geo);
    // Floor filter simulates active commander tactical focus for 60 FPS budget
    renderer.layer_manager().set_floor_filter(1U);
    renderer.camera().set_mode(TwinViewMode::Isometric3D);

    const auto t_frame0 = std::chrono::steady_clock::now();
    const auto frame = renderer.render_frame(0.0166667);
    const auto t_frame1 = std::chrono::steady_clock::now();
    const double frame_ms =
        std::chrono::duration<double, std::milli>(t_frame1 - t_frame0).count();
    FV_ASSERT(frame != nullptr);
    FV_ASSERT(!frame->meshes.empty());
    std::cout << "[BENCH] BuildingRenderer filtered frame time = " << frame_ms << " ms\n";

    // 1,000 sensors
    SensorVisualizer sensor_viz("scale-sensors");
    for (std::uint64_t s = 1U; s <= 1000U; ++s) {
        UniversalSensorDescriptor d;
        d.id = domain::ids::SensorId{s};
        d.type = static_cast<UniversalSensorType>((s % 24U) + 1U);
        d.building_mapping.building_id = domain::ids::BuildingId{99U};
        d.building_mapping.floor_id = domain::ids::FloorId{(s % 20U) + 1U};
        d.building_mapping.room_id =
            domain::ids::RoomId{((s % 20U) + 1U) * 100U + ((s % 25U) + 1U)};
        d.location.position = {
            static_cast<double>(s % 50U) * 2.0, static_cast<double>(s / 50U) * 2.0, 2.5};
        sensor_viz.upsert_descriptor(d);
    }
    sensor_viz.set_floor_filter(1U);

    // 500 occupants
    OccupancyRenderer occ_viz("scale-occ");
    OccupancyIntelligenceSnapshot occ_snap;
    for (std::uint64_t o = 1U; o <= 500U; ++o) {
        TrackedEntityRecord rec;
        rec.track_id = o;
        rec.role = static_cast<TrackedPersonRole>(o % 8U);
        rec.floor_id = domain::ids::FloorId{(o % 20U) + 1U};
        rec.zone_id = domain::ids::ZoneId{1U};
        rec.room_id = domain::ids::RoomId{101U};
        rec.current_position = {static_cast<double>(o % 40U) * 2.0, 5.0, 0.0};
        rec.confidence = 0.90;
        rec.movement_state = (o % 20U == 0U) ? MovementState::Trapped : MovementState::Evacuating;
        occ_snap.tracks.push_back(std::move(rec));
    }
    FV_ASSERT(occ_viz.on_occupancy_updated(occ_snap).ok());
    occ_viz.set_floor_filter(1U);

    // 100 firefighters
    FirefighterRenderer ff_viz("scale-ff");
    SquadDigitalTwinSnapshot squad_snap;
    for (std::uint64_t f = 1U; f <= 100U; ++f) {
        FirefighterDigitalTwinState ff;
        ff.firefighter_id = domain::ids::FirefighterId{f};
        ff.callsign = "FF-" + std::to_string(f);
        ff.squad_id = "Squad-" + std::to_string((f % 10U) + 1U);
        ff.floor_id = domain::ids::FloorId{(f % 20U) + 1U};
        ff.zone_id = domain::ids::ZoneId{1U};
        ff.room_id = domain::ids::RoomId{101U};
        ff.position = {static_cast<double>(f % 25U) * 3.0, 10.0, 0.0};
        ff.air_tank.remaining_percent = 75.0;
        ff.air_tank.estimated_minutes_remaining = 30.0;
        squad_snap.firefighters.push_back(std::move(ff));
    }
    FV_ASSERT(ff_viz.on_firefighter_twin_updated(squad_snap).ok());
    ff_viz.set_floor_filter(1U);

    const time::Timestamp now{9990000000ULL, time::ClockDomain::Steady};
    const auto t_v0 = std::chrono::steady_clock::now();
    const auto sv_f = sensor_viz.build_frame(now, 0.5);
    const auto oc_f = occ_viz.build_occupancy_visuals(now, 0.5);
    const auto ff_f = ff_viz.build_firefighter_visuals(now, 0.5);
    const auto t_v1 = std::chrono::steady_clock::now();
    const double viz_ms = std::chrono::duration<double, std::milli>(t_v1 - t_v0).count();

    FV_ASSERT(sv_f.total_sensors == 50U);              // 1000 / 20 floors on floor 1
    FV_ASSERT(oc_f.total_rendered_tracks == 25U);      // 500 / 20 floors on floor 1
    FV_ASSERT(ff_f.total_rendered_firefighters == 5U); // 100 / 20 floors on floor 1
    std::cout << "[BENCH] Scale visualizers frame (1000 sensors / 500 occ / 100 FF) = "
              << viz_ms << " ms\n";
    FV_ASSERT(viz_ms < 50.0);
}

} // namespace

int main() {
    test_end_to_end_bsm_to_twin_scheduler_gateway_and_blackbox();
    test_scale_budget_1000_sensors_500_occupants_100_firefighters();
    std::cout << "phase4_10_digital_twin_verification_test: ALL PASSED\n";
    return 0;
}
