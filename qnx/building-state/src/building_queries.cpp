#include "firevision/building_state/building_queries.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <mutex>
#include <sstream>
#include <unordered_map>

namespace firevision::building_state {

namespace {

[[nodiscard]] bool point_in_polygon(const geometry::Point3D& pt,
                                    const geometry::Polygon& poly) noexcept {
    const auto& v = poly.vertices;
    if (v.size() < 3U) {
        return false;
    }
    bool inside = false;
    for (std::size_t i = 0U, j = v.size() - 1U; i < v.size(); j = i++) {
        const bool cond_y = ((v[i].y > pt.y) != (v[j].y > pt.y));
        if (cond_y) {
            const double intersect_x =
                ((v[j].x - v[i].x) * (pt.y - v[i].y)) / (v[j].y - v[i].y) + v[i].x;
            if (pt.x < intersect_x) {
                inside = !inside;
            }
        }
    }
    if (inside) {
        return true;
    }
    // Include boundary vertices / edges deterministically
    constexpr double kEps = 1e-9;
    for (std::size_t i = 0U, j = v.size() - 1U; i < v.size(); j = i++) {
        const double minx = std::min(v[i].x, v[j].x) - kEps;
        const double maxx = std::max(v[i].x, v[j].x) + kEps;
        const double miny = std::min(v[i].y, v[j].y) - kEps;
        const double maxy = std::max(v[i].y, v[j].y) + kEps;
        if (pt.x >= minx && pt.x <= maxx && pt.y >= miny && pt.y <= maxy) {
            const double cross =
                (pt.x - v[i].x) * (v[j].y - v[i].y) - (pt.y - v[i].y) * (v[j].x - v[i].x);
            if (std::abs(cross) <= kEps) {
                return true;
            }
        }
    }
    return false;
}

[[nodiscard]] spatial::BoundingVolume polygon_volume(const geometry::Polygon& poly,
                                                     double z_min,
                                                     double z_max) noexcept {
    if (poly.vertices.empty()) {
        return spatial::BoundingVolume{};
    }
    double min_x = poly.vertices.front().x;
    double max_x = poly.vertices.front().x;
    double min_y = poly.vertices.front().y;
    double max_y = poly.vertices.front().y;
    for (std::size_t i = 1U; i < poly.vertices.size(); ++i) {
        min_x = std::min(min_x, poly.vertices[i].x);
        max_x = std::max(max_x, poly.vertices[i].x);
        min_y = std::min(min_y, poly.vertices[i].y);
        max_y = std::max(max_y, poly.vertices[i].y);
    }
    return spatial::BoundingVolume::from_box(geometry::BoundingBox{
        geometry::Point3D{min_x, min_y, z_min},
        geometry::Point3D{max_x, max_y, std::max(z_min, z_max)}});
}

[[nodiscard]] std::string make_box_cache_key(const char* prefix,
                                             const geometry::BoundingBox& box) {
    std::ostringstream oss;
    oss << std::setprecision(9) << prefix << ':' << box.min_corner.x << ',' << box.min_corner.y
        << ',' << box.min_corner.z << '|' << box.max_corner.x << ',' << box.max_corner.y << ','
        << box.max_corner.z;
    return oss.str();
}

[[nodiscard]] std::string make_knn_cache_key(const char* prefix,
                                             const geometry::Point3D& pt,
                                             std::size_t k) {
    std::ostringstream oss;
    oss << std::setprecision(9) << prefix << ':' << pt.x << ',' << pt.y << ',' << pt.z << "|k=" << k;
    return oss.str();
}

} // namespace

struct BuildingQueryEngine::SpatialAccelState {
    std::once_flag init_flag{};

    std::unordered_map<std::uint64_t, std::pair<double, double>> floor_z_span{};
    std::unordered_map<std::uint64_t, std::size_t> sensor_idx_by_id{};
    std::unordered_map<std::uint64_t, std::size_t> exit_idx_by_id{};
    std::unordered_map<std::uint64_t, std::size_t> occupant_idx_by_id{};
    std::unordered_map<std::uint64_t, std::size_t> room_idx_by_id{};
    std::unordered_map<std::uint64_t, spatial::BoundingVolume> room_volumes_by_id{};
    double max_room_half_extent{0.0};

    spatial::AdaptiveSpatialIndex<std::uint64_t> sensors_index{
        spatial::SpatialWorkloadHint::FrequentKNN};
    spatial::AdaptiveSpatialIndex<std::uint64_t> exits_index{
        spatial::SpatialWorkloadHint::FrequentKNN};
    spatial::AdaptiveSpatialIndex<std::uint64_t> occupants_index{
        spatial::SpatialWorkloadHint::Balanced};
    spatial::AdaptiveSpatialIndex<std::uint64_t> rooms_index{
        spatial::SpatialWorkloadHint::FrequentRegion};

    spatial::SpatialCache<std::string, std::vector<std::uint64_t>> cache{512U};
};

BuildingQueryEngine::BuildingQueryEngine(const StaticBuildingDigitalModel& static_dm,
                                         const WorldStateSnapshot& snapshot) noexcept
    : static_dm_(static_dm),
      snapshot_(snapshot),
      accel_(std::make_unique<SpatialAccelState>()) {}

BuildingQueryEngine::~BuildingQueryEngine() noexcept = default;

void BuildingQueryEngine::ensure_accel_built() const {
    if (!accel_) {
        return;
    }
    std::call_once(accel_->init_flag, [this]() {
        auto& s = *accel_;
        s.cache.sync_version(snapshot_.bsm_version, snapshot_.map_revision);

        for (const auto& fl : snapshot_.static_model.floors.floors) {
            const double z0 = fl.elevation.value();
            const double h = fl.height.value();
            s.floor_z_span.emplace(fl.id.value(), std::make_pair(z0, z0 + h));
        }

        s.sensor_idx_by_id.reserve(snapshot_.sensors.size());
        for (std::size_t i = 0U; i < snapshot_.sensors.size(); ++i) {
            const auto& sen = snapshot_.sensors[i];
            s.sensor_idx_by_id[sen.id.value()] = i;
            s.sensors_index.insert(sen.id.value(), sen.position);
        }

        const auto& exits = snapshot_.static_model.infrastructure.exits;
        s.exit_idx_by_id.reserve(exits.size());
        for (std::size_t i = 0U; i < exits.size(); ++i) {
            const auto& ex = exits[i];
            s.exit_idx_by_id[ex.id.value()] = i;
            double z = 0.0;
            if (const auto fit = s.floor_z_span.find(ex.floor_id.value());
                fit != s.floor_z_span.end()) {
                z = fit->second.first;
            }
            s.exits_index.insert(ex.id.value(), geometry::Point3D{ex.position.x, ex.position.y, z});
        }

        const auto& occs = snapshot_.dynamic_state.occupants;
        s.occupant_idx_by_id.reserve(occs.size());
        for (std::size_t i = 0U; i < occs.size(); ++i) {
            const auto& occ = occs[i];
            s.occupant_idx_by_id[occ.occupant_id.value()] = i;
            s.occupants_index.insert(occ.occupant_id.value(), occ.position);
        }

        const auto& rooms = snapshot_.static_model.rooms.rooms;
        s.room_idx_by_id.reserve(rooms.size());
        s.room_volumes_by_id.reserve(rooms.size());
        for (std::size_t i = 0U; i < rooms.size(); ++i) {
            const auto& rm = rooms[i];
            s.room_idx_by_id[rm.id.value()] = i;
            double z0 = 0.0;
            double z1 = rm.ceiling_height.value();
            if (const auto fit = s.floor_z_span.find(rm.floor_id.value());
                fit != s.floor_z_span.end()) {
                z0 = fit->second.first;
                z1 = (z1 > 0.0) ? (z0 + z1) : fit->second.second;
            }
            const spatial::BoundingVolume bv = polygon_volume(rm.boundary, z0, z1);
            if (bv.valid) {
                s.room_volumes_by_id[rm.id.value()] = bv;
                s.rooms_index.insert(rm.id.value(), bv.center);
                s.max_room_half_extent = std::max(s.max_room_half_extent, bv.radius);
            }
        }

        s.sensors_index.ensure_built();
        s.exits_index.ensure_built();
        s.occupants_index.ensure_built();
        s.rooms_index.ensure_built();
    });
}

core::Status BuildingQueryEngine::validate_options(const QueryOptions& opts) const {
    if (opts.max_results == 0U || opts.max_results > kMaxQueryResultLimit) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Query max_results must be in [1, 4096]");
    }
    if (opts.expected_min_bsm_version > snapshot_.bsm_version) {
        return core::Status::failure(core::ErrorCode::Timeout,
                                     "Snapshot bsm_version is older than expected_min_bsm_version");
    }
    return core::Status::success();
}

core::Result<QueryResultItem<FloorModel>> BuildingQueryEngine::find_floor(
    domain::ids::FloorId id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    for (const auto& f : snapshot_.static_model.floors.floors) {
        if (f.id == id) {
            return wrap_item(f);
        }
    }
    return core::Status::failure(core::ErrorCode::NotFound, "FloorId not found");
}

core::Result<QueryResultItem<RoomModel>> BuildingQueryEngine::find_room(
    domain::ids::RoomId id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    for (const auto& r : snapshot_.static_model.rooms.rooms) {
        if (r.id == id) {
            return wrap_item(r);
        }
    }
    return core::Status::failure(core::ErrorCode::NotFound, "RoomId not found");
}

core::Result<QueryResultItem<ZoneModel>> BuildingQueryEngine::find_zone(
    domain::ids::ZoneId id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    for (const auto& z : snapshot_.static_model.zones.zones) {
        if (z.id == id) {
            return wrap_item(z);
        }
    }
    return core::Status::failure(core::ErrorCode::NotFound, "ZoneId not found");
}

core::Result<QueryResultItem<DoorDynamicState>> BuildingQueryEngine::find_door_state(
    DoorId id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    for (const auto& d : snapshot_.dynamic_state.doors) {
        if (d.door_id == id) {
            return wrap_item(d);
        }
    }
    return core::Status::failure(core::ErrorCode::NotFound, "DoorId not found in dynamic state");
}

core::Result<QueryResultItem<ExitDynamicState>> BuildingQueryEngine::find_exit_state(
    domain::ids::ExitId id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    for (const auto& ex : snapshot_.dynamic_state.exits) {
        if (ex.exit_id == id) {
            return wrap_item(ex);
        }
    }
    return core::Status::failure(core::ErrorCode::NotFound, "ExitId not found in dynamic state");
}

core::Result<QueryResultItem<SensorRegistrationRecord>> BuildingQueryEngine::find_sensor(
    domain::ids::SensorId id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    ensure_accel_built();
    const auto it = accel_->sensor_idx_by_id.find(id.value());
    if (it != accel_->sensor_idx_by_id.end()) {
        return wrap_item(snapshot_.sensors[it->second]);
    }
    return core::Status::failure(core::ErrorCode::NotFound, "SensorId not found");
}

core::Result<QueryResultItem<EnvironmentalZoneCondition>>
BuildingQueryEngine::find_zone_condition(domain::ids::ZoneId id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    for (const auto& zc : snapshot_.environment.zone_conditions) {
        if (zc.zone_id == id) {
            return wrap_item(zc);
        }
    }
    return core::Status::failure(core::ErrorCode::NotFound, "ZoneCondition not found");
}

core::Result<QueryResultItem<HazardRegion>> BuildingQueryEngine::find_hazard(
    domain::ids::HazardId id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    for (const auto& hr : snapshot_.environment.hazard_regions) {
        if (hr.id == id) {
            return wrap_item(hr);
        }
    }
    return core::Status::failure(core::ErrorCode::NotFound, "HazardId not found");
}

core::Result<BoundedQueryList<RoomModel>> BuildingQueryEngine::rooms_on_floor(
    domain::ids::FloorId floor_id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    std::vector<RoomModel> matches;
    for (const auto& r : snapshot_.static_model.rooms.rooms) {
        if (r.floor_id == floor_id) {
            matches.push_back(r);
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const RoomModel& a, const RoomModel& b) { return a.id < b.id; });
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<ZoneModel>> BuildingQueryEngine::zones_on_floor(
    domain::ids::FloorId floor_id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    std::vector<ZoneModel> matches;
    for (const auto& z : snapshot_.static_model.zones.zones) {
        if (z.floor_id == floor_id) {
            matches.push_back(z);
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const ZoneModel& a, const ZoneModel& b) { return a.id < b.id; });
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<RoomModel>> BuildingQueryEngine::rooms_in_zone(
    domain::ids::ZoneId zone_id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    std::vector<RoomModel> matches;
    for (const auto& r : snapshot_.static_model.rooms.rooms) {
        if (r.zone_id == zone_id) {
            matches.push_back(r);
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const RoomModel& a, const RoomModel& b) { return a.id < b.id; });
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<SensorRegistrationRecord>> BuildingQueryEngine::sensors_in_zone(
    domain::ids::ZoneId zone_id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    std::vector<SensorRegistrationRecord> matches;
    for (const auto& s : snapshot_.sensors) {
        if (s.zone_id == zone_id) {
            matches.push_back(s);
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const SensorRegistrationRecord& a, const SensorRegistrationRecord& b) {
                  return a.id < b.id;
              });
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<HazardRegion>> BuildingQueryEngine::hazards_on_floor(
    domain::ids::FloorId floor_id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    std::vector<HazardRegion> matches;
    for (const auto& h : snapshot_.environment.hazard_regions) {
        if (h.floor_id == floor_id) {
            matches.push_back(h);
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const HazardRegion& a, const HazardRegion& b) { return a.id < b.id; });
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<OccupantDynamicState>> BuildingQueryEngine::occupants_in_zone(
    domain::ids::ZoneId zone_id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    std::vector<OccupantDynamicState> matches;
    for (const auto& o : snapshot_.dynamic_state.occupants) {
        if (o.zone_id == zone_id) {
            matches.push_back(o);
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const OccupantDynamicState& a, const OccupantDynamicState& b) {
                  return a.occupant_id < b.occupant_id;
              });
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<FirefighterDynamicState>> BuildingQueryEngine::firefighters_on_floor(
    domain::ids::FloorId floor_id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    std::vector<FirefighterDynamicState> matches;
    for (const auto& f : snapshot_.dynamic_state.firefighters) {
        if (f.floor_id == floor_id) {
            matches.push_back(f);
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const FirefighterDynamicState& a, const FirefighterDynamicState& b) {
                  return a.firefighter_id < b.firefighter_id;
              });
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<AdjacentSpaceInfo>> BuildingQueryEngine::adjacent_spaces(
    SpaceRef space, domain::ids::FloorId floor_id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    const auto node_res = static_dm_.graph().find_node(space, floor_id);
    if (!node_res.ok()) {
        return node_res.status();
    }

    const auto& records = static_dm_.graph().node_records();
    const auto& edges = static_dm_.graph().graph().edges_from(node_res.value());
    std::vector<AdjacentSpaceInfo> matches;
    matches.reserve(edges.size());
    for (const auto& e : edges) {
        if (e.to.value > 0U) {
            const std::size_t idx = static_cast<std::size_t>(e.to.value - 1U);
            if (idx < records.size()) {
                matches.push_back(AdjacentSpaceInfo{records[idx], e.weight});
            }
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const AdjacentSpaceInfo& a, const AdjacentSpaceInfo& b) {
                  if (a.neighbor.space.kind != b.neighbor.space.kind) {
                      return static_cast<std::uint8_t>(a.neighbor.space.kind) <
                             static_cast<std::uint8_t>(b.neighbor.space.kind);
                  }
                  if (a.neighbor.space.id != b.neighbor.space.id) {
                      return a.neighbor.space.id < b.neighbor.space.id;
                  }
                  return a.via_edge.via_infra_id < b.via_edge.via_infra_id;
              });
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<SensorRegistrationRecord>> BuildingQueryEngine::sensors_in_box(
    const geometry::BoundingBox& box, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    ensure_accel_built();

    const std::string key = make_box_cache_key("sensors_box", box);
    std::vector<std::uint64_t> matched_ids;
    if (auto cached = accel_->cache.get(key); cached.has_value()) {
        matched_ids = std::move(*cached);
    } else {
        matched_ids = accel_->sensors_index.query_region(box);
        std::sort(matched_ids.begin(), matched_ids.end());
        accel_->cache.put(key, spatial::detail::clone_cache_value(matched_ids));
    }

    std::vector<SensorRegistrationRecord> matches;
    matches.reserve(matched_ids.size());
    for (const std::uint64_t sid : matched_ids) {
        const auto it = accel_->sensor_idx_by_id.find(sid);
        if (it != accel_->sensor_idx_by_id.end()) {
            matches.push_back(snapshot_.sensors[it->second]);
        }
    }
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<SpatialQueryMatch<SensorRegistrationRecord>>>
BuildingQueryEngine::nearest_sensors(const geometry::Point3D& target,
                                     std::size_t k,
                                     const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    if (k == 0U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "nearest_sensors k must be >= 1");
    }
    ensure_accel_built();

    const std::string key = make_knn_cache_key("nearest_sensors", target, k);
    std::vector<std::uint64_t> ids;
    if (auto cached = accel_->cache.get(key); cached.has_value()) {
        ids = std::move(*cached);
    } else {
        ids = accel_->sensors_index.find_nearest(target, k);
        accel_->cache.put(key, spatial::detail::clone_cache_value(ids));
    }

    const spatial::SpatialIndexKind kind = accel_->sensors_index.selected_kind();
    std::vector<SpatialQueryMatch<SensorRegistrationRecord>> matches;
    matches.reserve(ids.size());
    for (const std::uint64_t sid : ids) {
        const auto it = accel_->sensor_idx_by_id.find(sid);
        if (it != accel_->sensor_idx_by_id.end()) {
            const auto& sen = snapshot_.sensors[it->second];
            const double d = std::sqrt(spatial::distance_squared(sen.position, target));
            matches.push_back(SpatialQueryMatch<SensorRegistrationRecord>{sen, d, kind});
        }
    }
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<SpatialQueryMatch<ExitModel>>> BuildingQueryEngine::nearest_exits(
    const geometry::Point3D& target, std::size_t k, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    if (k == 0U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "nearest_exits k must be >= 1");
    }
    ensure_accel_built();

    const std::string key = make_knn_cache_key("nearest_exits", target, k);
    std::vector<std::uint64_t> ids;
    if (auto cached = accel_->cache.get(key); cached.has_value()) {
        ids = std::move(*cached);
    } else {
        ids = accel_->exits_index.find_nearest(target, k);
        accel_->cache.put(key, spatial::detail::clone_cache_value(ids));
    }

    const spatial::SpatialIndexKind kind = accel_->exits_index.selected_kind();
    const auto& exits = snapshot_.static_model.infrastructure.exits;
    std::vector<SpatialQueryMatch<ExitModel>> matches;
    matches.reserve(ids.size());
    for (const std::uint64_t xid : ids) {
        const auto it = accel_->exit_idx_by_id.find(xid);
        if (it != accel_->exit_idx_by_id.end()) {
            const auto& ex = exits[it->second];
            double z = 0.0;
            if (const auto fit = accel_->floor_z_span.find(ex.floor_id.value());
                fit != accel_->floor_z_span.end()) {
                z = fit->second.first;
            }
            const geometry::Point3D p3{ex.position.x, ex.position.y, z};
            const double d = std::sqrt(spatial::distance_squared(p3, target));
            matches.push_back(SpatialQueryMatch<ExitModel>{ex, d, kind});
        }
    }
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<SpatialQueryMatch<OccupantDynamicState>>>
BuildingQueryEngine::nearest_occupants(const geometry::Point3D& target,
                                       std::size_t k,
                                       const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    if (k == 0U) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "nearest_occupants k must be >= 1");
    }
    ensure_accel_built();

    const std::string key = make_knn_cache_key("nearest_occupants", target, k);
    std::vector<std::uint64_t> ids;
    if (auto cached = accel_->cache.get(key); cached.has_value()) {
        ids = std::move(*cached);
    } else {
        ids = accel_->occupants_index.find_nearest(target, k);
        accel_->cache.put(key, spatial::detail::clone_cache_value(ids));
    }

    const spatial::SpatialIndexKind kind = accel_->occupants_index.selected_kind();
    std::vector<SpatialQueryMatch<OccupantDynamicState>> matches;
    matches.reserve(ids.size());
    for (const std::uint64_t oid : ids) {
        const auto it = accel_->occupant_idx_by_id.find(oid);
        if (it != accel_->occupant_idx_by_id.end()) {
            const auto& occ = snapshot_.dynamic_state.occupants[it->second];
            const double d = std::sqrt(spatial::distance_squared(occ.position, target));
            matches.push_back(SpatialQueryMatch<OccupantDynamicState>{occ, d, kind});
        }
    }
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<OccupantDynamicState>> BuildingQueryEngine::occupants_inside_zone(
    domain::ids::ZoneId zone_id, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    const auto zone_res = find_zone(zone_id, opts);
    if (!zone_res.ok()) {
        return zone_res.status();
    }
    const ZoneModel& zone = zone_res.value().value;
    if (zone.boundary.vertices.size() < 3U) {
        return occupants_in_zone(zone_id, opts);
    }

    ensure_accel_built();
    double z0 = -1.0;
    double z1 = 1e6;
    if (const auto fit = accel_->floor_z_span.find(zone.floor_id.value());
        fit != accel_->floor_z_span.end()) {
        z0 = fit->second.first - 0.1;
        z1 = fit->second.second + 0.1;
    }

    const spatial::BoundingVolume zone_bv = polygon_volume(zone.boundary, z0, z1);
    const std::vector<std::uint64_t> candidate_ids =
        accel_->occupants_index.query_region(zone_bv.aabb);

    std::vector<OccupantDynamicState> matches;
    matches.reserve(candidate_ids.size());
    for (const std::uint64_t oid : candidate_ids) {
        const auto it = accel_->occupant_idx_by_id.find(oid);
        if (it == accel_->occupant_idx_by_id.end()) {
            continue;
        }
        const auto& occ = snapshot_.dynamic_state.occupants[it->second];
        if (occ.floor_id == zone.floor_id && point_in_polygon(occ.position, zone.boundary)) {
            matches.push_back(occ);
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const OccupantDynamicState& a, const OccupantDynamicState& b) {
                  return a.occupant_id < b.occupant_id;
              });
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<SpatialQueryMatch<RoomModel>>> BuildingQueryEngine::rooms_in_radius(
    const geometry::Point3D& center, units::Distance radius, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    if (radius.value() < 0.0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "rooms_in_radius radius must be non-negative");
    }
    ensure_accel_built();

    const double r = radius.value();
    const double r_sq = r * r;
    const double pad = r + accel_->max_room_half_extent + 1e-6;
    const geometry::BoundingBox search_box{
        geometry::Point3D{center.x - pad, center.y - pad, center.z - pad},
        geometry::Point3D{center.x + pad, center.y + pad, center.z + pad}};

    const std::vector<std::uint64_t> cand_ids = accel_->rooms_index.query_region(search_box);
    const spatial::SpatialIndexKind kind = accel_->rooms_index.selected_kind();
    const auto& rooms = snapshot_.static_model.rooms.rooms;

    std::vector<SpatialQueryMatch<RoomModel>> matches;
    for (const std::uint64_t rid : cand_ids) {
        const auto bv_it = accel_->room_volumes_by_id.find(rid);
        const auto rm_it = accel_->room_idx_by_id.find(rid);
        if (bv_it == accel_->room_volumes_by_id.end() || rm_it == accel_->room_idx_by_id.end()) {
            continue;
        }
        const double d_sq = bv_it->second.min_distance_squared(center);
        if (d_sq <= r_sq) {
            matches.push_back(
                SpatialQueryMatch<RoomModel>{rooms[rm_it->second], std::sqrt(d_sq), kind});
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const SpatialQueryMatch<RoomModel>& a, const SpatialQueryMatch<RoomModel>& b) {
                  if (a.distance_m != b.distance_m) {
                      return a.distance_m < b.distance_m;
                  }
                  return a.item.id < b.item.id;
              });
    return finalize_list(std::move(matches), opts);
}

core::Result<BoundedQueryList<SpatialQueryMatch<SensorRegistrationRecord>>>
BuildingQueryEngine::sensors_near_fire(units::Distance radius, const QueryOptions& opts) const {
    const core::Status st = validate_options(opts);
    if (!st.ok()) {
        return st;
    }
    if (radius.value() < 0.0) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "sensors_near_fire radius must be non-negative");
    }
    ensure_accel_built();

    const double r = radius.value();
    const double r_sq = r * r;
    const spatial::SpatialIndexKind kind = accel_->sensors_index.selected_kind();
    std::unordered_map<std::uint64_t, double> best_dist_sq_by_sensor;

    for (const auto& hz : snapshot_.environment.hazard_regions) {
        if (hz.category != HazardCategory::Fire || hz.intensity <= 0.0 ||
            hz.footprint.vertices.empty()) {
            continue;
        }
        double z0 = 0.0;
        double z1 = 3.0;
        if (const auto fit = accel_->floor_z_span.find(hz.floor_id.value());
            fit != accel_->floor_z_span.end()) {
            z0 = fit->second.first;
            z1 = fit->second.second;
        }
        const spatial::BoundingVolume fire_bv = polygon_volume(hz.footprint, z0, z1);
        const geometry::BoundingBox query_box{
            geometry::Point3D{fire_bv.aabb.min_corner.x - r, fire_bv.aabb.min_corner.y - r,
                              fire_bv.aabb.min_corner.z - r},
            geometry::Point3D{fire_bv.aabb.max_corner.x + r, fire_bv.aabb.max_corner.y + r,
                              fire_bv.aabb.max_corner.z + r}};

        const std::vector<std::uint64_t> cand_ids = accel_->sensors_index.query_region(query_box);
        for (const std::uint64_t sid : cand_ids) {
            const auto sen_it = accel_->sensor_idx_by_id.find(sid);
            if (sen_it == accel_->sensor_idx_by_id.end()) {
                continue;
            }
            const double d_sq = fire_bv.min_distance_squared(snapshot_.sensors[sen_it->second].position);
            if (d_sq <= r_sq) {
                auto [it, inserted] = best_dist_sq_by_sensor.emplace(sid, d_sq);
                if (!inserted && d_sq < it->second) {
                    it->second = d_sq;
                }
            }
        }
    }

    std::vector<SpatialQueryMatch<SensorRegistrationRecord>> matches;
    matches.reserve(best_dist_sq_by_sensor.size());
    for (const auto& kv : best_dist_sq_by_sensor) {
        const auto sen_it = accel_->sensor_idx_by_id.find(kv.first);
        if (sen_it != accel_->sensor_idx_by_id.end()) {
            matches.push_back(SpatialQueryMatch<SensorRegistrationRecord>{
                snapshot_.sensors[sen_it->second], std::sqrt(kv.second), kind});
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const SpatialQueryMatch<SensorRegistrationRecord>& a,
                 const SpatialQueryMatch<SensorRegistrationRecord>& b) {
                  if (a.distance_m != b.distance_m) {
                      return a.distance_m < b.distance_m;
                  }
                  return a.item.id < b.item.id;
              });
    return finalize_list(std::move(matches), opts);
}

BuildingSpatialIndexStats BuildingQueryEngine::spatial_statistics() const {
    ensure_accel_built();
    BuildingSpatialIndexStats stats;
    stats.sensors_index = accel_->sensors_index.selected_kind();
    stats.exits_index = accel_->exits_index.selected_kind();
    stats.occupants_index = accel_->occupants_index.selected_kind();
    stats.rooms_index = accel_->rooms_index.selected_kind();
    stats.cache = accel_->cache.statistics();
    return stats;
}

} // namespace firevision::building_state
