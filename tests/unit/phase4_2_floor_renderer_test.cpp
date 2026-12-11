#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

#include "firevision/building_state/bsm_digital_twin_bridge.hpp"
#include "firevision/building_state/building_importer.hpp"
#include "firevision/core/ownership.hpp"
#include "firevision/digital_twin/digital_twin.hpp"
#include "firevision/time/time.hpp"
#include "test_harness.hpp"
#include "test_fixture_locator.hpp"

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::FloorRenderer>);

int main() {
    using namespace firevision;
    using namespace firevision::digital_twin;
    using namespace firevision::building_state;

    time::SimulationClock wall_clk("p42-wall", 12000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p42-mono", 12000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    // 1. Tactical Grid, Nav Graph, Stair Connectors, Overlays, Doors/Windows, Filter & Transparency
    {
        FloorRenderer fr;
        fr.set_grid_spacing(5.0);

        BuildingFloorSpec f1{1U, 0U, 0.0, 3.2, "Floor-1", {{0, 0}, {20, 0}, {20, 20}, {0, 20}}};
        BuildingFloorSpec f2{2U, 1U, 3.2, 3.2, "Floor-2", {{0, 0}, {20, 0}, {20, 20}, {0, 20}}};
        fr.configure_floor(
            f1, {{101U, 1U, "Lobby", 3.0, {{1, 1}, {9, 1}, {9, 9}, {1, 9}}, EpistemicVisualStatus::Known},
                 {102U, 1U, "Storage", 3.0, {{10, 1}, {18, 1}, {18, 9}, {10, 9}},
                  EpistemicVisualStatus::Unknown}});
        fr.configure_floor(
            f2, {{201U, 2U, "Ward", 3.0, {{1, 1}, {9, 1}, {9, 9}, {1, 9}}, EpistemicVisualStatus::Known}});

        fr.set_nav_edges(1U, {
            {1U, {5, 5}, {14, 5}, false, false, "Hallway"},
            {2U, {15, 15}, {15, 15}, true, false, "Stair-A"}});

        FloorZoneOverlaySpec fire_ov;
        fire_ov.zone_or_room_id = 102U;
        fire_ov.boundary = {{10, 1}, {18, 1}, {18, 9}, {10, 9}};
        fire_ov.kind = FloorZoneOverlayKind::FireZone;
        fire_ov.intensity = 0.90;
        fire_ov.epistemic = EpistemicVisualStatus::Known;

        FloorZoneOverlaySpec dmg_ov;
        dmg_ov.zone_or_room_id = 102U;
        dmg_ov.boundary = {{11, 2}, {15, 2}, {15, 6}, {11, 6}};
        dmg_ov.kind = FloorZoneOverlayKind::StructuralDamage;
        dmg_ov.intensity = 0.80;

        fr.set_zone_overlays(1U, {fire_ov, dmg_ov});
        fr.set_door_state(1U, {301U, {9.5, 5.0}, 1.2, DoorVisualState::Blocked, WindowVisualState::Unknown, "D1"});
        fr.set_window_state(1U, {401U, {1.0, 5.0}, 1.4, DoorVisualState::Unknown, WindowVisualState::BrokenVenting, "W1"});

        const auto frame1 = fr.build_floor_frame(1U);
        FV_ASSERT(frame1.has_value() && frame1->visible);
        FV_ASSERT(!frame1->grid_lines.empty());
        FV_ASSERT(frame1->nav_graph_lines.size() == 1U);
        FV_ASSERT(frame1->stair_connector_lines.size() == 1U);
        FV_ASSERT(frame1->zone_overlay_meshes.size() == 1U);
        FV_ASSERT(frame1->damage_meshes.size() == 1U);
        FV_ASSERT(frame1->door_meshes.size() == 1U);
        FV_ASSERT(frame1->window_meshes.size() == 1U);
        FV_ASSERT(frame1->labels.size() == 2U);
        // Translucent overlay safety check (alpha <= 0.45)
        FV_ASSERT(frame1->zone_overlay_meshes[0].vertices[0].color.a <= 0.46f);
        // Unknown room label never renders green/clear
        FV_ASSERT(frame1->labels[1].epistemic == EpistemicVisualStatus::Unknown);
        FV_ASSERT(frame1->labels[1].color == palette::kUnknownStale);

        // Room hit test & floor filtering
        const auto picked = fr.pick_room_at(1U, 5.0, 5.0);
        FV_ASSERT(picked.has_value() && *picked == 101U);

        fr.set_floor_filter(1U);
        fr.set_floor_alpha(1U, 0.65f);
        const auto visible = fr.build_all_visible_frames();
        FV_ASSERT(visible.size() == 1U && visible[0].floor_id == 1U);
        FV_ASSERT(visible[0].floor_alpha <= 0.66f);
    }

    // 2. BsmDigitalTwinBridge::sync_floor_renderer + 4-Thread Concurrency Stress
    {
        const std::string fixture = tests::locate_fixture("synthetic_building_v1.json");
        FV_ASSERT(!fixture.empty());
        const BuildingImporter importer(&sync_tp);
        const auto mgr_res = importer.import_into_world_manager(
            fixture, time::Duration::from_seconds(60), sync_tp, nullptr);
        FV_ASSERT(mgr_res.ok());
        auto& world_mgr = *mgr_res.value();

        BuildingRenderer br(&sync_tp);
        FloorRenderer fr;
        BsmDigitalTwinBridge bridge(world_mgr, br, "p42-bridge");
        FV_ASSERT(bridge.sync_floor_renderer(fr).ok());

        const auto frames = fr.build_all_visible_frames();
        FV_ASSERT(!frames.empty());

        std::atomic<int> errs{0};
        std::vector<std::thread> workers;
        for (int t = 0; t < 4; ++t) {
            workers.emplace_back([&, t]() {
                for (int i = 0; i < 40; ++i) {
                    if (t == 0 && !bridge.sync_floor_renderer(fr).ok()) {
                        errs.fetch_add(1);
                    }
                    const auto vf = fr.build_all_visible_frames();
                    if (vf.empty()) {
                        errs.fetch_add(1);
                    }
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
        FV_ASSERT(errs.load() == 0);

        std::printf("Phase 4.2 Floor Renderer Test Passed: floors=%zu, grid_lines=%zu, labels=%zu\n",
                    frames.size(), frames[0].grid_lines.size(), frames[0].labels.size());
    }

    return 0;
}
