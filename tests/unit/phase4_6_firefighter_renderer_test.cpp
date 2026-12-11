#include "firevision/digital_twin/visualizers/firefighter_renderer.hpp"
#include "firevision/sensors/firefighter_twin_engine.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <thread>

namespace {

using namespace firevision;
using namespace firevision::digital_twin;
using namespace firevision::sensors;

void test_live_squad_alerts_scba_and_eta() {
    FirefighterDigitalTwinEngine engine;
    FirefighterRenderer renderer("ff-viz-test");
    auto scoped = engine.register_sink_scoped(&renderer);

    ExitTarget ex;
    ex.exit_id = domain::ids::ExitId{8001U};
    ex.floor_id = domain::ids::FloorId{1U};
    ex.position = {40.0, 0.0, 0.0};
    ex.label = "Lobby Door";
    ex.passable = true;
    engine.add_candidate_exit(ex);

    renderer.set_room_target_position(202U, {20.0, 8.0, 0.0});

    const time::Timestamp t0{1000000000ULL, time::ClockDomain::Steady};

    // Nominal firefighter ENGINE-1 (moves to build breadcrumbs)
    FirefighterTelemetryInput ff1;
    ff1.firefighter_id = domain::ids::FirefighterId{101U};
    ff1.callsign = "ENGINE-1";
    ff1.squad_id = "Alpha";
    ff1.building_id = domain::ids::BuildingId{1U};
    ff1.floor_id = domain::ids::FloorId{1U};
    ff1.zone_id = domain::ids::ZoneId{1U};
    ff1.room_id = domain::ids::RoomId{201U};
    ff1.position = {5.0, 2.0, 0.0};
    ff1.heart_rate_bpm = 112.0;
    ff1.air_tank_pressure_bar = 290.0;
    ff1.observed_at = t0;
    assert(engine.ingest_telemetry(ff1).ok());

    FirefighterMissionAssignment m1;
    m1.mission_id = 11U;
    m1.mission_type = "InteriorAttack";
    m1.target_floor_id = domain::ids::FloorId{1U};
    m1.target_room_id = domain::ids::RoomId{202U};
    m1.status = FirefighterMissionStatus::InteriorAttack;
    m1.assigned_at = t0;
    assert(engine.assign_mission(ff1.firefighter_id, m1, t0).ok());

    ff1.position = {7.0, 2.5, 0.0};
    ff1.observed_at = time::Timestamp{3000000000ULL, time::ClockDomain::Steady};
    assert(engine.ingest_telemetry(ff1).ok());

    // Low-air warning firefighter ENGINE-2
    FirefighterTelemetryInput ff2;
    ff2.firefighter_id = domain::ids::FirefighterId{102U};
    ff2.callsign = "ENGINE-2";
    ff2.squad_id = "Alpha";
    ff2.building_id = domain::ids::BuildingId{1U};
    ff2.floor_id = domain::ids::FloorId{1U};
    ff2.zone_id = domain::ids::ZoneId{1U};
    ff2.room_id = domain::ids::RoomId{201U};
    ff2.position = {9.0, 3.0, 0.0};
    ff2.heart_rate_bpm = 152.0;
    ff2.air_tank_pressure_bar = 55.0; // Low air alarm (< 25%)
    ff2.observed_at = time::Timestamp{3100000000ULL, time::ClockDomain::Steady};
    assert(engine.ingest_telemetry(ff2).ok());

    // Critical Mayday firefighter LADDER-1
    FirefighterTelemetryInput ff3;
    ff3.firefighter_id = domain::ids::FirefighterId{103U};
    ff3.callsign = "LADDER-1";
    ff3.squad_id = "Bravo";
    ff3.building_id = domain::ids::BuildingId{1U};
    ff3.floor_id = domain::ids::FloorId{2U};
    ff3.zone_id = domain::ids::ZoneId{2U};
    ff3.room_id = domain::ids::RoomId{301U};
    ff3.position = {12.0, 6.0, 3.2};
    ff3.heart_rate_bpm = 190.0;
    ff3.air_tank_pressure_bar = 25.0;
    ff3.mayday_triggered = true;
    ff3.observed_at = time::Timestamp{3200000000ULL, time::ClockDomain::Steady};
    assert(engine.ingest_telemetry(ff3).ok());

    const FirefighterRenderFrame frame =
        renderer.build_firefighter_visuals(time::Timestamp{3500000000ULL, time::ClockDomain::Steady}, 0.25);

    assert(frame.total_rendered_firefighters == 3U);
    assert(frame.badge_meshes.size() == 3U);
    assert(frame.scba_bar_meshes.size() == 3U);
    assert(frame.warning_count == 1U);
    assert(frame.critical_mayday_rit_count == 1U);
    assert(frame.low_air_count == 2U);
    assert(frame.alert_halo_meshes.size() == 2U); // Warning + Critical
    assert(!frame.breadcrumb_lines.empty());
    assert(frame.mission_lines.size() == 1U);
    assert(frame.labels.size() == 3U);

    // Check individual tiers & colors
    assert(frame.firefighters[0].alert_tier == FirefighterAlertTier::Nominal);
    assert(frame.firefighters[0].badge_color == palette::kSelectedCyan);
    assert(frame.firefighters[0].exit_eta_s.has_value());

    assert(frame.firefighters[1].alert_tier == FirefighterAlertTier::Warning);
    assert(frame.firefighters[1].badge_color == palette::kWarning);
    assert(frame.labels[1].text.find("[LOW_AIR]") != std::string::npos);

    assert(frame.firefighters[2].alert_tier == FirefighterAlertTier::Critical);
    assert(frame.labels[2].text.find("[MAYDAY]") != std::string::npos);

    // Squad filter
    renderer.set_squad_filter("Bravo");
    const FirefighterRenderFrame bravo =
        renderer.build_firefighter_visuals(time::Timestamp{3500000000ULL, time::ClockDomain::Steady}, 0.5);
    assert(bravo.total_rendered_firefighters == 1U);
    assert(bravo.firefighters[0].callsign == "LADDER-1");

    // Floor filter
    renderer.set_squad_filter("");
    renderer.set_floor_filter(1U);
    const FirefighterRenderFrame floor1 =
        renderer.build_firefighter_visuals(time::Timestamp{3500000000ULL, time::ClockDomain::Steady}, 0.5);
    assert(floor1.total_rendered_firefighters == 2U);
}

void test_breadcrumb_cap_and_thread_safety() {
    FirefighterRenderer renderer("ff-concurrent");

    SquadDigitalTwinSnapshot snap;
    FirefighterDigitalTwinState st;
    st.firefighter_id = domain::ids::FirefighterId{909U};
    st.callsign = "RESCUE-9";
    st.squad_id = "Rescue";
    st.floor_id = domain::ids::FloorId{1U};
    st.zone_id = domain::ids::ZoneId{1U};
    st.room_id = domain::ids::RoomId{1U};
    st.air_tank.remaining_percent = 80.0;
    st.air_tank.estimated_minutes_remaining = 32.0;
    snap.firefighters.push_back(st);

    for (std::size_t i = 0U; i < 140U; ++i) {
        snap.snapshot_sequence = static_cast<std::uint64_t>(i + 1U);
        snap.firefighters[0].position = {static_cast<double>(i) * 0.4, 1.0, 0.0};
        assert(renderer.on_firefighter_twin_updated(snap).ok());
    }
    assert(renderer.cached_breadcrumb_length(909U) ==
           FirefighterRenderer::kMaxBreadcrumbPointsPerFirefighter);

    std::thread writer([&]() {
        for (std::uint64_t k = 141U; k < 200U; ++k) {
            snap.snapshot_sequence = k;
            snap.firefighters[0].position = {static_cast<double>(k) * 0.4, 1.5, 0.0};
            assert(renderer.on_firefighter_twin_updated(snap).ok());
        }
    });
    std::thread reader([&]() {
        for (std::uint64_t k = 0U; k < 60U; ++k) {
            const FirefighterRenderFrame f = renderer.build_firefighter_visuals(
                time::Timestamp{k * 1000ULL, time::ClockDomain::Steady}, 0.5);
            assert(f.total_rendered_firefighters <= 1U);
        }
    });
    writer.join();
    reader.join();

    const FirefighterRenderFrame f1 =
        renderer.build_firefighter_visuals(time::Timestamp{999ULL, time::ClockDomain::Steady}, 0.2);
    FirefighterRenderFrame f2(f1);
    FirefighterRenderFrame f3;
    f3 = f2;
    assert(f3.total_rendered_firefighters == f1.total_rendered_firefighters);
    assert(f3.breadcrumb_lines.size() == f1.breadcrumb_lines.size());
}

} // namespace

int main() {
    test_live_squad_alerts_scba_and_eta();
    test_breadcrumb_cap_and_thread_safety();
    std::cout << "phase4_6_firefighter_renderer_test: ALL PASSED\n";
    return 0;
}
