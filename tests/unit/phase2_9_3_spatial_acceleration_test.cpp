#include "test_harness.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "firevision/building_state/building_queries.hpp"
#include "firevision/spatial/spatial_acceleration.hpp"

namespace {

std::vector<std::uint64_t> reference_knn(
    const std::vector<std::pair<std::uint64_t, firevision::geometry::Point3D>>& pts,
    const firevision::geometry::Point3D& target,
    std::size_t k) {
    struct Cand {
        double d_sq;
        std::uint64_t id;
    };
    std::vector<Cand> cands;
    cands.reserve(pts.size());
    for (const auto& p : pts) {
        cands.push_back(Cand{firevision::spatial::distance_squared(p.second, target), p.first});
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
        if (a.d_sq != b.d_sq) return a.d_sq < b.d_sq;
        return a.id < b.id;
    });
    std::vector<std::uint64_t> out;
    for (std::size_t i = 0U; i < std::min(k, cands.size()); ++i) {
        out.push_back(cands[i].id);
    }
    return out;
}

std::vector<std::uint64_t> reference_region(
    const std::vector<std::pair<std::uint64_t, firevision::geometry::Point3D>>& pts,
    const firevision::geometry::BoundingBox& box) {
    std::vector<std::uint64_t> out;
    for (const auto& p : pts) {
        if (box.contains(p.second)) {
            out.push_back(p.first);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

firevision::building_state::StaticBuildingDigitalModel make_multifloor_dm() {
    using namespace firevision;
    using namespace firevision::building_state;

    const domain::ids::BuildingId b_id(301U);
    const domain::ids::FloorId f1(1U);
    const domain::ids::FloorId f2(2U);
    const geometry::Rectangle fp{
        geometry::Point2D{0.0, 0.0},
        geometry::Size2D{units::Distance(60.0), units::Distance(40.0)}};

    StaticBuildingModel m;
    m.identity.id = b_id;
    m.identity.name = "Spatial Accel Facility";
    m.identity.classification = BuildingClassification::Commercial;
    m.identity.site = SiteMetadata{"site-sp", "1 Spatial Way", "Lab", "00000"};
    m.identity.declared_floor_count = 2U;
    m.identity.provenance = ValueProvenance{
        "spatial-map-v1", ProvenanceKind::SyntheticDemo,
        time::Timestamp(1000ULL, time::ClockDomain::System), 1U};

    m.floors.building_id = b_id;
    m.floors.floors.push_back(FloorModel{f1, b_id, 0, "G", FloorKind::Ground,
                                         units::Distance(0.0), units::Distance(4.0), fp});
    m.floors.floors.push_back(FloorModel{f2, b_id, 1, "1", FloorKind::Standard,
                                         units::Distance(4.0), units::Distance(4.0), fp});

    const geometry::Polygon zone1_poly{{{0.0, 0.0}, {15.0, 0.0}, {15.0, 15.0}, {0.0, 15.0}}};
    const geometry::Polygon room1_poly{{{0.0, 0.0}, {10.0, 0.0}, {10.0, 10.0}, {0.0, 10.0}}};
    const geometry::Polygon room2_poly{{{30.0, 20.0}, {45.0, 20.0}, {45.0, 32.0}, {30.0, 32.0}}};

    m.zones.building_id = b_id;
    m.zones.zones.push_back(ZoneModel{
        domain::ids::ZoneId(10U), b_id, f1, "Zone-G-West",
        ZoneClassification::FireCompartment, zone1_poly, {domain::ids::RoomId(101U)}, {}});

    m.rooms.building_id = b_id;
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(101U), f1, domain::ids::ZoneId(10U),
                                      "WestLobby", RoomType::Lobby, room1_poly, units::Distance(3.8)});
    m.rooms.rooms.push_back(RoomModel{domain::ids::RoomId(201U), f2, domain::ids::ZoneId(0U),
                                      "EastLab", RoomType::Office, room2_poly, units::Distance(3.5)});

    m.infrastructure.building_id = b_id;
    m.infrastructure.staircases.push_back(StaircaseModel{
        domain::ids::StairId(301U), b_id, "CoreStair",
        geometry::Point2D{12.0, 5.0}, units::Distance(1.8), {f1, f2}, true});
    m.infrastructure.exits.push_back(ExitModel{
        domain::ids::ExitId(501U), f1, "SouthExit",
        geometry::Point2D{5.0, 0.0}, units::Distance(2.2), SpaceRef{SpaceKind::Room, 101U}, true});
    m.infrastructure.exits.push_back(ExitModel{
        domain::ids::ExitId(502U), f1, "EastExit",
        geometry::Point2D{42.0, 0.0}, units::Distance(2.2), SpaceRef{SpaceKind::Room, 101U}, true});

    const auto res = StaticBuildingDigitalModelFactory::create(
        m, validation::ValidationContext{"Test", "Spatial"});
    FV_ASSERT(res.ok());
    return res.value();
}

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::spatial;
    using namespace firevision::building_state;

    // 1. Cross-verify GridIndex, KDTree, QuadTree, and Octree against exact baseline
    std::mt19937_64 rng(2932026ULL);
    std::uniform_real_distribution<double> dist_xy(0.0, 100.0);
    std::uniform_real_distribution<double> dist_z(0.0, 30.0);

    std::vector<std::pair<std::uint64_t, geometry::Point3D>> dataset;
    dataset.reserve(250U);

    ConcreteGridIndex<std::uint64_t> grid(8.0);
    ConcreteKDTree<std::uint64_t> kdtree;
    ConcreteQuadTree<std::uint64_t> quadtree;
    ConcreteOctree<std::uint64_t> octree;

    for (std::uint64_t id = 1U; id <= 250U; ++id) {
        const geometry::Point3D pt{dist_xy(rng), dist_xy(rng), dist_z(rng)};
        dataset.emplace_back(id, pt);
        grid.insert(id, pt);
        kdtree.insert(id, pt);
        quadtree.insert(id, pt);
        octree.insert(id, pt);
    }

    const geometry::Point3D query_pt{45.0, 52.0, 12.0};
    const auto exact_k = reference_knn(dataset, query_pt, 7U);
    FV_ASSERT(grid.find_nearest(query_pt, 7U) == exact_k);
    FV_ASSERT(kdtree.find_nearest(query_pt, 7U) == exact_k);
    FV_ASSERT(quadtree.find_nearest(query_pt, 7U) == exact_k);
    FV_ASSERT(octree.find_nearest(query_pt, 7U) == exact_k);

    const geometry::BoundingBox box{geometry::Point3D{20.0, 20.0, 5.0},
                                    geometry::Point3D{65.0, 70.0, 22.0}};
    const auto exact_box = reference_region(dataset, box);
    FV_ASSERT(grid.query_region(box) == exact_box);
    FV_ASSERT(kdtree.query_region(box) == exact_box);
    FV_ASSERT(quadtree.query_region(box) == exact_box);
    FV_ASSERT(octree.query_region(box) == exact_box);

    // 2. BoundingVolume & Automatic Index Selection (Grid, KDTree, QuadTree, Octree)
    const BoundingVolume bv1 = BoundingVolume::from_box(geometry::BoundingBox{{0.0, 0.0, 0.0}, {10.0, 10.0, 2.0}});
    const BoundingVolume bv2 = BoundingVolume::from_sphere(geometry::Point3D{9.0, 9.0, 1.0}, 2.0);
    FV_ASSERT(bv1.intersects(bv2));
    FV_ASSERT(bv1.contains(geometry::Point3D{5.0, 5.0, 1.0}));

    AdaptiveSpatialIndex<std::uint64_t> idx_grid(SpatialWorkloadHint::UniformGrid, 5.0);
    AdaptiveSpatialIndex<std::uint64_t> idx_kd(SpatialWorkloadHint::FrequentKNN);
    AdaptiveSpatialIndex<std::uint64_t> idx_quad(SpatialWorkloadHint::Balanced);
    AdaptiveSpatialIndex<std::uint64_t> idx_oct(SpatialWorkloadHint::Balanced);

    for (std::uint64_t i = 1U; i <= 20U; ++i) {
        const double v = static_cast<double>(i) * 2.0;
        idx_grid.insert(i, {v, v, 0.0});
        idx_kd.insert(i, {v, v, v});
        idx_quad.insert(i, {v, v, 1.0});        // Z span == 0.0 (planar) -> QuadTree
        idx_oct.insert(i, {v, v, v * 2.0});     // Z span > 3.5 (3D multi-floor) -> Octree
    }
    FV_ASSERT(idx_grid.selected_kind() == SpatialIndexKind::Grid);
    FV_ASSERT(idx_kd.selected_kind() == SpatialIndexKind::KDTree);
    FV_ASSERT(idx_quad.selected_kind() == SpatialIndexKind::QuadTree);
    FV_ASSERT(idx_oct.selected_kind() == SpatialIndexKind::Octree);
    FV_ASSERT(idx_oct.position_of(5U).has_value());
    FV_ASSERT(idx_oct.query_radius({10.0, 10.0, 20.0}, 5.0).size() >= 1U);

    // 3. SpatialCache LRU & BSM version invalidation
    SpatialCache<std::string, int> cache(2U);
    cache.sync_version(1U, 1U);
    cache.put("a", 10);
    cache.put("b", 20);
    FV_ASSERT(cache.get("a").value() == 10); // 'a' becomes MRU; 'b' is LRU
    cache.put("c", 30);                      // evicts 'b'
    FV_ASSERT(!cache.get("b").has_value());
    FV_ASSERT(cache.get("c").value() == 30);
    FV_ASSERT(cache.statistics().evictions == 1U);
    cache.sync_version(2U, 1U); // version bump invalidates entries
    FV_ASSERT(!cache.get("a").has_value());
    FV_ASSERT(cache.statistics().invalidations == 1U);

    // 4. BuildingQueryEngine Spatial Acceleration Queries
    time::DefaultTimeProvider tp;
    WorldStateManager mgr(make_multifloor_dm(), time::Duration::from_seconds(30), tp);
    const auto now = tp.steady_clock().now();
    const DynamicObservationMeta meta{
        "sp-src", ProvenanceKind::SyntheticDemo, EpistemicLabel::Known, 0.95, now, now, 1U};

    auto reg_sensor = [&](std::uint64_t sid, double x, double y, double z, domain::ids::FloorId fid) {
        SensorRegistrationRecord s;
        s.id = domain::ids::SensorId(sid);
        s.type = SensorType::TemperatureSensor;
        s.floor_id = fid;
        s.zone_id = (fid.value() == 1U) ? domain::ids::ZoneId(10U) : domain::ids::ZoneId(0U);
        s.position = geometry::Point3D{x, y, z};
        s.source_id = "sen-" + std::to_string(sid);
        s.provenance = ProvenanceKind::SyntheticDemo;
        s.health = SensorHealthStatus::Online;
        s.calibration = CalibrationMetadata{"v1", now, now, 1.0, 0.0, true};
        s.max_reading_age = time::Duration::from_seconds(10);
        FV_ASSERT(mgr.register_sensor(UpdateEnvelope{"setup", sid}, s).ok());
    };
    reg_sensor(10U, 4.0, 4.0, 1.5, domain::ids::FloorId(1U));
    reg_sensor(11U, 7.0, 6.0, 1.5, domain::ids::FloorId(1U));
    reg_sensor(12U, 40.0, 28.0, 5.5, domain::ids::FloorId(2U));

    // Occupants (101 inside Zone-10 polygon, 102 outside Zone-10 polygon on same floor, 103 on F2)
    FV_ASSERT(mgr.apply_occupant_update(
        {"setup", 20U},
        OccupantDynamicState{domain::ids::OccupantId(101U), domain::ids::FloorId(1U),
                             domain::ids::ZoneId(0U), {5.0, 5.0, 0.5}, 1U, false, meta}).ok());
    FV_ASSERT(mgr.apply_occupant_update(
        {"setup", 21U},
        OccupantDynamicState{domain::ids::OccupantId(102U), domain::ids::FloorId(1U),
                             domain::ids::ZoneId(0U), {25.0, 25.0, 0.5}, 1U, false, meta}).ok());
    FV_ASSERT(mgr.apply_occupant_update(
        {"setup", 22U},
        OccupantDynamicState{domain::ids::OccupantId(103U), domain::ids::FloorId(2U),
                             domain::ids::ZoneId(0U), {35.0, 25.0, 4.5}, 1U, false, meta}).ok());

    // Fire hazard near (4.0, 4.0) on Floor 1
    HazardRegion fire;
    fire.id = domain::ids::HazardId(801U);
    fire.floor_id = domain::ids::FloorId(1U);
    fire.zone_id = domain::ids::ZoneId(10U);
    fire.category = HazardCategory::Fire;
    fire.source_kind = EnvironmentSourceKind::Measured;
    fire.footprint = geometry::Polygon{{{3.0, 3.0}, {6.0, 3.0}, {6.0, 6.0}, {3.0, 6.0}}};
    fire.intensity = 0.85;
    fire.meta = meta;
    FV_ASSERT(mgr.update_hazard_region({"setup", 30U}, fire).ok());

    const auto snap = mgr.snapshot();
    BuildingQueryEngine qe(mgr.static_digital_model(), snap);

    // Nearest sensors (repeat call tests SpatialCache hit)
    const auto ns1 = qe.nearest_sensors({4.5, 4.5, 1.5}, 2U);
    FV_ASSERT(ns1.ok() && ns1.value().items.size() == 2U);
    FV_ASSERT(ns1.value().items[0].item.id.value() == 10U);
    FV_ASSERT(ns1.value().items[0].index_used == SpatialIndexKind::KDTree);
    const auto ns2 = qe.nearest_sensors({4.5, 4.5, 1.5}, 2U);
    FV_ASSERT(ns2.ok() && ns2.value().items.size() == 2U);
    FV_ASSERT(qe.spatial_statistics().cache.hits >= 1U);

    // Nearest exits
    const auto ne = qe.nearest_exits({6.0, 2.0, 0.0}, 1U);
    FV_ASSERT(ne.ok() && ne.value().items.size() == 1U);
    FV_ASSERT(ne.value().items[0].item.id.value() == 501U);

    // Nearest occupants
    const auto no = qe.nearest_occupants({34.0, 24.0, 4.5}, 1U);
    FV_ASSERT(no.ok() && no.value().items.size() == 1U);
    FV_ASSERT(no.value().items[0].item.occupant_id.value() == 103U);

    // Occupants inside Zone-10 polygon (should return 101 even without zone_id tagged)
    const auto oz = qe.occupants_inside_zone(domain::ids::ZoneId(10U));
    FV_ASSERT(oz.ok() && oz.value().items.size() == 1U);
    FV_ASSERT(oz.value().items[0].occupant_id.value() == 101U);

    // Rooms in radius
    const auto rr = qe.rooms_in_radius({11.0, 5.0, 1.0}, units::Distance(2.0));
    FV_ASSERT(rr.ok() && rr.value().items.size() == 1U);
    FV_ASSERT(rr.value().items[0].item.id.value() == 101U);

    // Sensors near fire
    const auto sf = qe.sensors_near_fire(units::Distance(2.0));
    FV_ASSERT(sf.ok() && sf.value().items.size() == 2U);
    FV_ASSERT(sf.value().items[0].item.id.value() == 10U);
    FV_ASSERT(sf.value().items[1].item.id.value() == 11U);

    return 0;
}
