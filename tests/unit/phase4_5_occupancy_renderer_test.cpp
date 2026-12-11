#include "firevision/digital_twin/visualizers/occupancy_renderer.hpp"
#include "firevision/sensors/occupancy_intelligence_engine.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <set>
#include <thread>
#include <vector>

namespace {

using namespace firevision;
using namespace firevision::digital_twin;
using namespace firevision::sensors;

void test_all_eight_roles_and_live_engine_integration() {
    OccupancyIntelligenceEngine engine;
    OccupancyRenderer renderer("occ-viz-test");
    auto scoped = engine.register_sink_scoped(&renderer);

    ExitTarget exit_main;
    exit_main.exit_id = domain::ids::ExitId{9001U};
    exit_main.floor_id = domain::ids::FloorId{1U};
    exit_main.position = {30.0, 2.0, 0.0};
    exit_main.label = "East Exit";
    exit_main.passable = true;
    engine.add_candidate_exit(exit_main);

    renderer.set_room_geometry({101U, 1U, 10U, 0.0, 25.0,
                                {{0.0, 0.0}, {5.0, 0.0}, {5.0, 5.0}, {0.0, 5.0}}});
    renderer.set_congestion_threshold(3U);

    const std::vector<TrackedPersonRole> roles = {
        TrackedPersonRole::People,
        TrackedPersonRole::Firefighter,
        TrackedPersonRole::Visitor,
        TrackedPersonRole::Disabled,
        TrackedPersonRole::Child,
        TrackedPersonRole::Patient,
        TrackedPersonRole::Security,
        TrackedPersonRole::Maintenance,
    };

    // Verify all 8 roles map to distinct glyph shapes
    std::set<OccupantGlyphShape> shapes;
    for (const auto r : roles) {
        shapes.insert(OccupancyRenderer::shape_for(r));
    }
    assert(shapes.size() == 8U);

    const time::Timestamp t0{1000000000ULL, time::ClockDomain::Steady};
    for (std::size_t i = 0U; i < roles.size(); ++i) {
        OccupancyObservationInput obs;
        obs.track_id = 5000U + static_cast<std::uint64_t>(i);
        obs.role = roles[i];
        obs.group_count = (i == 0U) ? 4U : 1U;
        obs.building_id = domain::ids::BuildingId{1U};
        obs.floor_id = domain::ids::FloorId{1U};
        obs.zone_id = domain::ids::ZoneId{10U};
        obs.room_id = domain::ids::RoomId{101U};
        obs.position = {1.0 + static_cast<double>(i), 2.0, 0.0};
        obs.measured_velocity = Velocity3D{1.1, 0.0, 0.0};
        obs.confidence = 0.92;
        obs.observed_at = t0;
        obs.trapped_flag = (roles[i] == TrackedPersonRole::Patient);
        const auto res = engine.ingest_observation(obs);
        assert(res.ok());
    }

    // Emit second update for track 5000 so breadcrumb trail has >= 2 points
    OccupancyObservationInput move_obs;
    move_obs.track_id = 5000U;
    move_obs.role = TrackedPersonRole::People;
    move_obs.group_count = 4U;
    move_obs.building_id = domain::ids::BuildingId{1U};
    move_obs.floor_id = domain::ids::FloorId{1U};
    move_obs.zone_id = domain::ids::ZoneId{10U};
    move_obs.room_id = domain::ids::RoomId{101U};
    move_obs.position = {3.2, 2.0, 0.0};
    move_obs.measured_velocity = Velocity3D{1.1, 0.0, 0.0};
    move_obs.confidence = 0.95;
    move_obs.observed_at = time::Timestamp{3000000000ULL, time::ClockDomain::Steady};
    assert(engine.ingest_observation(move_obs).ok());

    const OccupancyRenderFrame frame =
        renderer.build_occupancy_visuals(time::Timestamp{3500000000ULL, time::ClockDomain::Steady}, 0.25);

    assert(frame.total_rendered_tracks == 8U);
    assert(frame.glyph_meshes.size() == 8U);
    assert(frame.labels.size() == 8U);
    assert(frame.vulnerable_count == 3U); // Disabled, Child, Patient
    assert(frame.trapped_or_stalled_count == 1U);
    assert(frame.trapped_halo_meshes.size() == 1U);
    assert(frame.group_total_people == 11U); // 4 + 7*1
    assert(!frame.historical_trail_lines.empty());
    assert(!frame.predicted_path_lines.empty());
    assert(!frame.destination_lines.empty());
    assert(frame.congested_zone_count == 1U);
    assert(frame.congestion_meshes.size() == 1U);
    assert(frame.congestion_zones[0].heat_color.a <= 0.40f + 1e-5f);

    // Role filter
    renderer.set_role_filter(TrackedPersonRole::Patient);
    const OccupancyRenderFrame filtered =
        renderer.build_occupancy_visuals(time::Timestamp{3500000000ULL, time::ClockDomain::Steady}, 0.5);
    assert(filtered.total_rendered_tracks == 1U);
    assert(filtered.occupants[0].trapped_or_stalled);
    assert(filtered.occupants[0].label.find("Trapped") != std::string::npos);

    // Floor filter excluding floor 1
    renderer.set_role_filter(std::nullopt);
    renderer.set_floor_filter(2U);
    const OccupancyRenderFrame floor2 =
        renderer.build_occupancy_visuals(time::Timestamp{3500000000ULL, time::ClockDomain::Steady}, 0.5);
    assert(floor2.total_rendered_tracks == 0U);
    assert(floor2.congested_zone_count == 0U);
}

void test_trail_ring_buffer_cap_and_thread_safety() {
    OccupancyRenderer renderer("occ-concurrent");

    OccupancyIntelligenceSnapshot snap;
    snap.snapshot_sequence = 1U;
    TrackedEntityRecord rec;
    rec.track_id = 777U;
    rec.role = TrackedPersonRole::Security;
    rec.floor_id = domain::ids::FloorId{1U};
    rec.zone_id = domain::ids::ZoneId{1U};
    rec.room_id = domain::ids::RoomId{1U};
    rec.confidence = 0.88;
    rec.movement_state = MovementState::Moving;
    snap.tracks.push_back(rec);

    for (std::size_t step = 0U; step < 140U; ++step) {
        snap.snapshot_sequence = static_cast<std::uint64_t>(step + 1U);
        snap.tracks[0].current_position = {static_cast<double>(step) * 0.5, 1.0, 0.0};
        assert(renderer.on_occupancy_updated(snap).ok());
    }
    assert(renderer.cached_trail_length(777U) == OccupancyRenderer::kMaxBreadcrumbPointsPerTrack);

    // Concurrent updates and build_occupancy_visuals reads under TSan
    std::thread writer([&]() {
        for (std::uint64_t k = 141U; k < 200U; ++k) {
            snap.snapshot_sequence = k;
            snap.tracks[0].current_position = {static_cast<double>(k) * 0.5, 2.0, 0.0};
            assert(renderer.on_occupancy_updated(snap).ok());
        }
    });
    std::thread reader([&]() {
        for (std::uint64_t k = 0U; k < 60U; ++k) {
            const OccupancyRenderFrame f =
                renderer.build_occupancy_visuals(
                    time::Timestamp{k * 1000ULL, time::ClockDomain::Steady}, 0.5);
            assert(f.total_rendered_tracks <= 1U);
        }
    });
    writer.join();
    reader.join();

    // Verify copy semantics on OccupancyRenderFrame
    const OccupancyRenderFrame f1 =
        renderer.build_occupancy_visuals(time::Timestamp{999ULL, time::ClockDomain::Steady}, 0.1);
    OccupancyRenderFrame f2(f1);
    OccupancyRenderFrame f3;
    f3 = f2;
    assert(f3.total_rendered_tracks == f1.total_rendered_tracks);
    assert(f3.historical_trail_lines.size() == f1.historical_trail_lines.size());
}

} // namespace

int main() {
    test_all_eight_roles_and_live_engine_integration();
    test_trail_ring_buffer_cap_and_thread_safety();
    std::cout << "phase4_5_occupancy_renderer_test: ALL PASSED\n";
    return 0;
}
