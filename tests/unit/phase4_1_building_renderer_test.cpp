#include <atomic>
#include <cmath>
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
    firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::BuildingRenderer>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::SceneGraph>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::LayerManager>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::CameraController>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::BsmDigitalTwinBridge>);

int main() {
    using namespace firevision;
    using namespace firevision::digital_twin;
    using namespace firevision::building_state;

    time::SimulationClock wall_clk("p41-wall", 11000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p41-mono", 11000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    // 1. Multi-Floor Building Mesh, Views (Top/Iso/Persp/Ortho/Section/Explosion), Picking & Layers
    {
        BuildingRenderer renderer(&sync_tp);
        renderer.camera().set_reduced_motion(true);

        BuildingGeometryInput geom;
        geom.building_id = 10U;
        geom.building_name = "HQ-Tower";
        geom.map_revision = 1U;
        geom.bsm_version = 1U;
        geom.floors.reserve(2U);
        {
            BuildingFloorSpec f1{};
            f1.floor_id = 1U;
            f1.floor_index = 0U;
            f1.elevation_m = 0.0;
            f1.floor_height_m = 3.2;
            f1.label = "GroundFloor";
            f1.footprint.push_back({0.0, 0.0});
            f1.footprint.push_back({20.0, 0.0});
            f1.footprint.push_back({20.0, 20.0});
            f1.footprint.push_back({0.0, 20.0});
            geom.floors.push_back(std::move(f1));

            BuildingFloorSpec f2{};
            f2.floor_id = 2U;
            f2.floor_index = 1U;
            f2.elevation_m = 3.2;
            f2.floor_height_m = 3.2;
            f2.label = "SecondFloor";
            f2.footprint.push_back({0.0, 0.0});
            f2.footprint.push_back({20.0, 0.0});
            f2.footprint.push_back({20.0, 20.0});
            f2.footprint.push_back({0.0, 20.0});
            geom.floors.push_back(std::move(f2));
        }

        geom.rooms.reserve(2U);
        {
            BuildingRoomSpec r1{};
            r1.room_id = 101U;
            r1.floor_id = 1U;
            r1.label = "Lobby";
            r1.ceiling_height_m = 3.0;
            r1.boundary.push_back({1.0, 1.0});
            r1.boundary.push_back({9.0, 1.0});
            r1.boundary.push_back({9.0, 9.0});
            r1.boundary.push_back({1.0, 9.0});
            r1.epistemic = EpistemicVisualStatus::Known;
            geom.rooms.push_back(std::move(r1));

            BuildingRoomSpec r2{};
            r2.room_id = 201U;
            r2.floor_id = 2U;
            r2.label = "ServerRoom";
            r2.ceiling_height_m = 3.0;
            r2.boundary.push_back({1.0, 1.0});
            r2.boundary.push_back({9.0, 1.0});
            r2.boundary.push_back({9.0, 9.0});
            r2.boundary.push_back({1.0, 9.0});
            r2.epistemic = EpistemicVisualStatus::Stale;
            geom.rooms.push_back(std::move(r2));
        }

        geom.doors.push_back({301U, 1U, {5.0, 9.0}, 1.2, true, false, false, "LobbyDoor"});
        geom.windows.push_back({401U, 1U, {1.0, 5.0}, 1.5, 1.0, true});
        {
            BuildingStairSpec st{};
            st.stair_id = 501U;
            st.floor_ids.push_back(1U);
            st.floor_ids.push_back(2U);
            st.position = {15.0, 15.0};
            st.width_m = 1.6;
            st.enclosed = true;
            st.blocked = false;
            st.label = "StairA";
            geom.staircases.push_back(std::move(st));
        }
        {
            BuildingElevatorSpec el{};
            el.elevator_id = 601U;
            el.floor_ids.push_back(1U);
            el.floor_ids.push_back(2U);
            el.position = {15.0, 5.0};
            el.width_m = 2.0;
            el.depth_m = 2.0;
            el.fire_service_capable = true;
            el.faulted = false;
            el.label = "Elev1";
            geom.elevators.push_back(std::move(el));
        }
        {
            BuildingEscapeRouteSpec er{};
            er.route_id = 701U;
            er.floor_id = 1U;
            er.points.push_back({5.0, 5.0, 0.2});
            er.points.push_back({5.0, 18.0, 0.2});
            er.label = "Egress1";
            geom.escape_routes.push_back(std::move(er));
        }

        renderer.load_building(geom);
        const auto iso = renderer.render_frame();
        FV_ASSERT(iso != nullptr);
        FV_ASSERT(!iso->meshes.empty());
        FV_ASSERT(!iso->lines.empty());
        FV_ASSERT(!iso->labels.empty());
        FV_ASSERT(iso->stats.total_triangles > 20U);

        // Verify TopView, Perspective, Orthographic, SectionView, ExplosionView
        renderer.camera().set_mode(TwinViewMode::TopView);
        const auto top = renderer.render_frame();
        FV_ASSERT(top->camera.mode == TwinViewMode::TopView);

        renderer.camera().set_mode(TwinViewMode::Perspective);
        renderer.camera().orbit(15.0, -5.0);
        renderer.camera().zoom(0.8);
        renderer.camera().pan(1.0, -1.0);
        const auto persp = renderer.render_frame();
        FV_ASSERT(persp->camera.mode == TwinViewMode::Perspective);

        renderer.camera().set_mode(TwinViewMode::Orthographic);
        const auto ortho = renderer.render_frame();
        FV_ASSERT(ortho->camera.mode == TwinViewMode::Orthographic);

        // SectionView at z = 1.5 clips high wall tops & reduces triangles cleanly
        renderer.camera().set_mode(TwinViewMode::SectionView);
        renderer.camera().set_section_height(1.5, true);
        const auto sec = renderer.render_frame();
        FV_ASSERT(sec->camera.section_active);
        FV_ASSERT(sec->stats.total_triangles < iso->stats.total_triangles);

        // ExplosionView shifts floor 2 vertically by +8.0m
        renderer.camera().set_mode(TwinViewMode::ExplosionView);
        renderer.camera().set_explosion_gap(8.0);
        const auto exp = renderer.render_frame();
        bool saw_elevated_floor2 = false;
        for (const auto& mb : exp->meshes) {
            if (mb.entity.kind == EntityKind::Floor && mb.entity.domain_id == 2U) {
                if (mb.world_bounds.aabb.max_corner.z > 10.0) {
                    saw_elevated_floor2 = true;
                }
            }
        }
        FV_ASSERT(saw_elevated_floor2);

        // Ray picking hits GroundFloor Lobby room & selection updates color
        renderer.camera().set_mode(TwinViewMode::Isometric3D);
        (void)renderer.render_frame();
        const RayHit hit = renderer.pick_ray({{5.0, 5.0, 1.5}, {0.0, 0.0, -1.0}});
        FV_ASSERT(hit.hit);
        FV_ASSERT(hit.entity.kind == EntityKind::Room && hit.entity.domain_id == 101U);

        renderer.scene_graph().select_node(hit.node_id);
        const auto sel_snap = renderer.render_frame();
        FV_ASSERT(sel_snap->selected_node_id == hit.node_id);

        // Floor filter & Layer visibility culling
        renderer.layer_manager().set_floor_filter(1U);
        const auto f1 = renderer.render_frame();
        FV_ASSERT(f1->stats.culled_nodes > 0U);
        renderer.layer_manager().set_floor_filter(std::nullopt);
        renderer.layer_manager().set_layer_visible(TwinLayer::Walls, false);
        const auto nowalls = renderer.render_frame();
        FV_ASSERT(nowalls->stats.total_triangles < iso->stats.total_triangles);
    }

    // 2. Full BsmDigitalTwinBridge Sync + "FVDT" Codec + 4-Thread Concurrent Render & Pick Stress
    {
        const std::string fixture = tests::locate_fixture("synthetic_building_v1.json");
        FV_ASSERT(!fixture.empty());
        const BuildingImporter importer(&sync_tp);
        const auto mgr_res = importer.import_into_world_manager(
            fixture, time::Duration::from_seconds(60), sync_tp, nullptr);
        FV_ASSERT(mgr_res.ok());
        auto& world_mgr = *mgr_res.value();

        BuildingRenderer renderer(&sync_tp);
        renderer.camera().set_reduced_motion(true);
        BsmDigitalTwinBridge bridge(world_mgr, renderer, "p41-bsm-twin");
        FV_ASSERT(bridge.sync_now().ok());
        FV_ASSERT(bridge.full_rebuilds() == 1U);
        FV_ASSERT(bridge.sync_count() == 1U);

        // Apply dynamic door state -> incremental BSM version bump without full rebuild
        const auto& sm = world_mgr.static_digital_model().model();
        if (!sm.infrastructure.doors.empty()) {
            DoorDynamicState dds;
            dds.door_id = sm.infrastructure.doors.front().id;
            dds.status = DoorDynamicStatus::Blocked;
            dds.meta.source_id = "p41-test";
            dds.meta.provenance = ProvenanceKind::VerifiedFacilityMap;
            dds.meta.epistemic = EpistemicLabel::Known;
            dds.meta.confidence = 0.95;
            dds.meta.event_time = mono_clk.now();
            dds.meta.receive_time = mono_clk.now();
            dds.meta.evidence_id = 1U;
            FV_ASSERT(world_mgr.apply_door_update(UpdateEnvelope{"p41-test", 1U}, dds).ok());
            FV_ASSERT(bridge.sync_now().ok());
            FV_ASSERT(bridge.full_rebuilds() == 1U);
            FV_ASSERT(bridge.last_synced_bsm_version() >= 1U);
        }

        const auto snap = renderer.render_frame();
        FV_ASSERT(snap != nullptr && !snap->meshes.empty());

        // Verify FVDT binary round-trip + tamper rejection + JSON export
        auto encoded = DigitalTwinBinaryCodec::serialize_snapshot(*snap);
        const auto decoded = DigitalTwinBinaryCodec::deserialize_snapshot(encoded);
        FV_ASSERT(decoded.ok());
        FV_ASSERT(decoded.value() == *snap);

        encoded[encoded.size() - 1U] ^= 0xFFU;
        FV_ASSERT(!DigitalTwinBinaryCodec::deserialize_snapshot(encoded).ok());

        const std::string js = DigitalTwinBinaryCodec::to_json(*snap);
        FV_ASSERT(js.find("\"view_mode\":\"Isometric3D\"") != std::string::npos);

        // Concurrent render/pick/sync stress
        std::atomic<int> err_cnt{0};
        std::atomic<std::uint64_t> frames_rendered{0U};
        std::vector<std::thread> workers;
        for (int t = 0; t < 4; ++t) {
            workers.emplace_back([&, t]() {
                for (int i = 0; i < 40; ++i) {
                    if (t == 0 && !bridge.sync_now().ok()) {
                        err_cnt.fetch_add(1);
                    }
                    auto s = renderer.render_frame(0.016);
                    if (s == nullptr || s->meshes.empty()) {
                        err_cnt.fetch_add(1);
                    } else {
                        frames_rendered.fetch_add(1U, std::memory_order_relaxed);
                    }
                    (void)renderer.pick_ray({{3.0, 3.0, 5.0}, {0.0, 0.0, -1.0}});
                }
            });
        }
        for (auto& w : workers) {
            w.join();
        }
        FV_ASSERT(err_cnt.load() == 0);
        FV_ASSERT(frames_rendered.load() == 160U);

        std::printf("Phase 4.1 Building Renderer Test Passed: meshes=%zu, tris=%llu, "
                    "frames=%llu, frame_build_ns=%llu\n",
                    snap->meshes.size(),
                    static_cast<unsigned long long>(snap->stats.total_triangles),
                    static_cast<unsigned long long>(frames_rendered.load()),
                    static_cast<unsigned long long>(snap->stats.frame_build_ns));
    }

    return 0;
}
