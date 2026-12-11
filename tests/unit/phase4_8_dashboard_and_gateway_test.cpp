#include "firevision/digital_twin/dashboard/dashboard_model.hpp"
#include "firevision/digital_twin/rendering/building_renderer.hpp"
#include "firevision/digital_twin/serialization/export_manager.hpp"
#include "firevision/qnx_gateway/twin_gateway_service.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <thread>

namespace {

using namespace firevision;
using namespace firevision::digital_twin;
using namespace firevision::qnx_gateway;
using namespace firevision::sensors;

void test_dashboard_17_panels_pages_themes_and_filters() {
    BuildingRenderer building_renderer;
    BuildingGeometryInput geo;
    geo.building_id = 1U;
    geo.building_name = "Metro Terminal";
    geo.map_revision = 1U;
    geo.bsm_version = 42U;
    geo.floors.push_back({1U, 0U, 0.0, 3.5, "Concourse", {{0.0, 0.0}, {20.0, 0.0}, {20.0, 15.0}, {0.0, 15.0}}});
    geo.rooms.push_back({101U, 1U, "Ticketing Hall", 3.2, {{1.0, 1.0}, {9.0, 1.0}, {9.0, 8.0}, {1.0, 8.0}}, EpistemicVisualStatus::Known});
    building_renderer.load_building(geo);

    const auto rsnap_ptr = building_renderer.render_frame(0.016);
    assert(rsnap_ptr != nullptr);
    const RenderSnapshot& rsnap = *rsnap_ptr;

    DashboardStateInputs inputs;
    inputs.render_snapshot = rsnap;

    SensorVisualizationFrame sframe;
    sframe.total_sensors = 12U;
    sframe.alarm_count = 2U;
    inputs.sensor_frame = sframe;

    OccupancyIntelligenceSnapshot occ;
    occ.total_active_occupants = 18U;
    occ.vulnerable_count = 3U;
    occ.stalled_or_trapped_count = 1U;
    inputs.occupancy = occ;

    SquadDigitalTwinSnapshot squad;
    squad.total_firefighters = 4U;
    squad.mayday_or_rit_count = 1U;
    inputs.squad = squad;

    BuildingHazardSnapshot haz;
    haz.unsafe_room_count = 2U;
    inputs.hazards = haz;

    BuildingRiskAssessment risk;
    risk.threat_level = ThreatLevel::High;
    CommandSuggestion cs;
    cs.suggestion_id = 1U;
    cs.floor_id = domain::ids::FloorId{1U};
    cs.command_text = "Deploy Engine-1 to North Concourse";
    risk.command_suggestions.push_back(cs);
    inputs.risk = risk;

    BuildingDecisionPlan dec;
    dec.overall_threat = ThreatLevel::High;
    dec.mission_assignments.push_back(DecisionMissionAssignment{});
    dec.resource_allocations.push_back(ResourceAllocationItem{});
    inputs.decision_plan = dec;

    TimelineEntryVm tl;
    tl.event_id = 10U;
    tl.category = "ALARM";
    tl.description = "Smoke alarm Concourse East";
    inputs.timeline_events.push_back(tl);

    DashboardModel model("cmd-center-test");
    model.update_from_state(inputs, time::Timestamp{5000000ULL, time::ClockDomain::Steady});

    // All 17 panels present on Command Center Dark theme
    model.set_theme(DashboardTheme::Dark);
    const DashboardSnapshot dark_snap = model.snapshot();
    assert(dark_snap.panels.size() == kDashboardPanelCount);
    assert(dark_snap.panels.size() == 17U);
    assert(dark_snap.palette.background == palette::kBackground);
    assert(dark_snap.active_page == DashboardPage::CommandCenter);
    assert(!dark_snap.replay_read_only);
    assert(dark_snap.active_alarms == 2U);
    assert(dark_snap.trapped_occupants == 1U);
    assert(dark_snap.mayday_or_rit_count == 1U);
    assert(dark_snap.alerts.size() == 1U);
    assert(dark_snap.find_panel(DashboardPanelId::AiRecommendations) != nullptr);

    // Light theme + search filter + docking + fullscreen + bookmark
    model.set_theme(DashboardTheme::Light);
    model.dock_panel(DashboardPanelId::Alerts, DockSlot::Left, 1U, 0.30, 0.45);
    model.set_fullscreen_panel(DashboardPanelId::LiveMap);
    model.add_bookmark({0U, "Critical Ticketing Alert", DashboardPage::CommandCenter, 1U, 101U, 5000000ULL});
    DashboardFilter flt;
    flt.search_query = "firefighter";
    flt.floor_id = 1U;
    model.set_search_filter(flt);

    const DashboardSnapshot light_snap = model.snapshot();
    assert(light_snap.active_theme == DashboardTheme::Light);
    assert(!(light_snap.palette.background == palette::kBackground));
    assert(light_snap.fullscreen_panel == DashboardPanelId::LiveMap);
    assert(light_snap.bookmarks.size() == 1U);
    assert(!light_snap.matching_panels().empty());
    assert(model.remove_bookmark(1U));

    // Guide page sets simulated badge + read-only guard
    model.set_page(DashboardPage::Guide);
    const DashboardSnapshot guide_snap = model.snapshot();
    assert(guide_snap.simulated_mode);
    assert(guide_snap.replay_read_only);
    assert(guide_snap.panels[0].status_badge.find("SIMULATED/") == 0U);

    // ExportManager checks (SVG, JSON Frame, JSON Dashboard, GPU Buffers)
    const std::string svg = ExportManager::export_svg_floor(rsnap, 1U);
    assert(svg.find("<svg") != std::string::npos);
    assert(svg.find("</svg>") != std::string::npos);
    const std::string fjson = ExportManager::export_json_frame(rsnap);
    assert(fjson.find("\"bsm_version\":42") != std::string::npos);
    const std::string djson = ExportManager::export_json_dashboard(dark_snap);
    assert(djson.find("\"panel_count\":17") != std::string::npos);
    const GpuBufferBundle gpu = ExportManager::export_gpu_buffers(rsnap);
    assert(gpu.vertex_count > 0U);
    assert(gpu.vertex_floats.size() == gpu.vertex_count * GpuBufferBundle::kVertexFloatStride);
}

void test_action_safety_and_gateway_bounded_ipc() {
    DashboardModel model("safety-gw-test");
    TwinGatewayService gateway(3U, "qnx-gw-test");

    bool forwarded = false;
    gateway.register_moc_intent_forwarder([&](const OperatorCommandIntent& cmd) {
        (void)cmd;
        forwarded = true;
        return core::Status::success();
    });

    OperatorCommandIntent unconfirmed;
    unconfirmed.intent_id = 1U;
    unconfirmed.operator_id = "ic-01";
    unconfirmed.action_kind = "Dispatch";
    unconfirmed.reason = "Rescue Room 101";
    unconfirmed.operator_confirmed = false;
    const auto r_unconf = gateway.submit_operator_intent(model, unconfirmed);
    assert(!r_unconf.accepted);
    assert(!forwarded);

    // Block in BlackBox page (read-only guarantee)
    model.set_page(DashboardPage::BlackBox);
    OperatorCommandIntent confirmed = unconfirmed;
    confirmed.operator_confirmed = true;
    const auto r_bb = gateway.submit_operator_intent(model, confirmed);
    assert(!r_bb.accepted);
    assert(r_bb.blocked_read_only);
    assert(!forwarded);

    // Allow in CommandCenter with confirmation & reason
    model.set_page(DashboardPage::CommandCenter);
    const auto r_ok = gateway.submit_operator_intent(model, confirmed);
    assert(r_ok.accepted);
    assert(!r_ok.executed_autonomously);
    assert(forwarded);
    assert(gateway.forwarded_intents() == 1U);
    assert(gateway.blocked_intents() == 2U);

    // Bounded queue drop-oldest + concurrent producer/consumer TSan test
    RenderSnapshot rsnap;
    rsnap.bsm_version = 10U;
    const DashboardSnapshot dsnap = model.snapshot();
    for (int i = 0; i < 5; ++i) {
        gateway.publish(rsnap, dsnap);
    }
    assert(gateway.queue_depth() == 3U);
    assert(gateway.dropped_packets() == 2U);
    assert(gateway.published_packets() == 5U);

    std::thread pub([&]() {
        for (int k = 0; k < 40; ++k) {
            rsnap.bsm_version = static_cast<std::uint64_t>(100 + k);
            gateway.publish(rsnap, dsnap);
        }
    });
    std::thread sub([&]() {
        for (int k = 0; k < 40; ++k) {
            (void)gateway.poll_next();
        }
    });
    pub.join();
    sub.join();
}

} // namespace

int main() {
    test_dashboard_17_panels_pages_themes_and_filters();
    test_action_safety_and_gateway_bounded_ipc();
    std::cout << "phase4_8_dashboard_and_gateway_test: ALL PASSED\n";
    return 0;
}
