#include "firevision/digital_twin/rendering/building_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <utility>

#include "firevision/digital_twin/rendering/mesh_builder.hpp"

namespace firevision::digital_twin {

namespace {

bool ray_intersects_aabb(const Ray3D& ray, const spatial::BoundingVolume& bv, double& t_min_out) noexcept {
    if (!bv.valid) {
        return false;
    }
    const auto& mn = bv.aabb.min_corner;
    const auto& mx = bv.aabb.max_corner;
    double tmin = 0.0;
    double tmax = 1e12;
    const double orig[3] = {ray.origin.x, ray.origin.y, ray.origin.z};
    const double dir[3] = {ray.direction.dx, ray.direction.dy, ray.direction.dz};
    const double bmin[3] = {mn.x, mn.y, mn.z};
    const double bmax[3] = {mx.x, mx.y, mx.z};

    for (int i = 0; i < 3; ++i) {
        if (std::fabs(dir[i]) < 1e-12) {
            if (orig[i] < bmin[i] || orig[i] > bmax[i]) {
                return false;
            }
        } else {
            const double inv_d = 1.0 / dir[i];
            double t1 = (bmin[i] - orig[i]) * inv_d;
            double t2 = (bmax[i] - orig[i]) * inv_d;
            if (t1 > t2) {
                std::swap(t1, t2);
            }
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) {
                return false;
            }
        }
    }
    t_min_out = tmin;
    return true;
}

bool ray_intersects_triangle(const Ray3D& ray,
                             geometry::Point3D v0,
                             geometry::Point3D v1,
                             geometry::Point3D v2,
                             double& t_out) noexcept {
    const double e1x = v1.x - v0.x;
    const double e1y = v1.y - v0.y;
    const double e1z = v1.z - v0.z;
    const double e2x = v2.x - v0.x;
    const double e2y = v2.y - v0.y;
    const double e2z = v2.z - v0.z;

    const double px = ray.direction.dy * e2z - ray.direction.dz * e2y;
    const double py = ray.direction.dz * e2x - ray.direction.dx * e2z;
    const double pz = ray.direction.dx * e2y - ray.direction.dy * e2x;
    const double det = e1x * px + e1y * py + e1z * pz;
    if (std::fabs(det) < 1e-10) {
        return false;
    }
    const double inv_det = 1.0 / det;
    const double tx = ray.origin.x - v0.x;
    const double ty = ray.origin.y - v0.y;
    const double tz = ray.origin.z - v0.z;
    const double u = (tx * px + ty * py + tz * pz) * inv_det;
    if (u < 0.0 || u > 1.0) {
        return false;
    }
    const double qx = ty * e1z - tz * e1y;
    const double qy = tz * e1x - tx * e1z;
    const double qz = tx * e1y - ty * e1x;
    const double v = (ray.direction.dx * qx + ray.direction.dy * qy + ray.direction.dz * qz) * inv_det;
    if (v < 0.0 || u + v > 1.0) {
        return false;
    }
    const double t = (e2x * qx + e2y * qy + e2z * qz) * inv_det;
    if (t <= 1e-6) {
        return false;
    }
    t_out = t;
    return true;
}

} // namespace

BuildingRenderer::BuildingRenderer(const time::TimeProvider* time_provider)
    : time_provider_(time_provider) {}

std::uint64_t BuildingRenderer::make_node_id(EntityKind kind, std::uint64_t domain_id) noexcept {
    return (static_cast<std::uint64_t>(kind) << 56U) | (domain_id & 0x00FFFFFFFFFFFFFFULL);
}

time::Timestamp BuildingRenderer::current_timestamp() const noexcept {
    if (time_provider_ != nullptr) {
        return time_provider_->steady_clock().now();
    }
    return fallback_clock_.now();
}

void BuildingRenderer::load_building(const BuildingGeometryInput& input) {
    std::lock_guard<std::mutex> lock(mutex_);
    scene_.clear();
    building_id_ = input.building_id;
    map_revision_ = input.map_revision;
    bsm_version_ = input.bsm_version;
    degraded_ = input.degraded;
    degraded_reason_ = input.degraded_reason;

    const std::uint64_t bldg_node_id = make_node_id(EntityKind::Building, std::max<std::uint64_t>(1U, input.building_id));
    SceneNode bldg;
    bldg.node_id = bldg_node_id;
    bldg.parent_id = 1U;
    bldg.entity = EntityRef{EntityKind::Building, input.building_id, 0U};
    bldg.layer = TwinLayer::BuildingShell;
    bldg.pickable = false;
    bldg.label = input.building_name.empty() ? "Building" : input.building_name;
    scene_.upsert_node(std::move(bldg));

    std::map<std::uint64_t, BuildingFloorSpec> floor_map;
    for (const auto& fl : input.floors) {
        floor_map[fl.floor_id] = fl;
        const std::uint64_t fnid = make_node_id(EntityKind::Floor, fl.floor_id);
        SceneNode fnode;
        fnode.node_id = fnid;
        fnode.parent_id = bldg_node_id;
        fnode.entity = EntityRef{EntityKind::Floor, fl.floor_id, 0U};
        fnode.layer = TwinLayer::Floors;
        fnode.floor_id = fl.floor_id;
        fnode.floor_index = fl.floor_index;
        fnode.is_floor_root = true;
        fnode.clippable = false;
        fnode.label = fl.label;
        fnode.mesh = MeshBuilder::build_floor_slab(
            fl.footprint, fl.elevation_m, 0.20, palette::kFloorPlate, fnid);
        fnode.local_bounds = MeshBuilder::compute_mesh_bounds(fnode.mesh);
        scene_.upsert_node(std::move(fnode));
    }

    for (const auto& rm : input.rooms) {
        const auto fit = floor_map.find(rm.floor_id);
        const double z0 = (fit != floor_map.end()) ? fit->second.elevation_m : 0.0;
        const std::uint64_t parent_floor =
            (fit != floor_map.end()) ? make_node_id(EntityKind::Floor, rm.floor_id) : bldg_node_id;
        const std::uint64_t rnid = make_node_id(EntityKind::Room, rm.room_id);

        SceneNode rnode;
        rnode.node_id = rnid;
        rnode.parent_id = parent_floor;
        rnode.entity = EntityRef{EntityKind::Room, rm.room_id, 0U};
        rnode.layer = TwinLayer::Rooms;
        rnode.floor_id = rm.floor_id;
        rnode.clippable = false;
        rnode.epistemic = rm.epistemic;
        rnode.label = rm.label;
        rnode.mesh = MeshBuilder::build_room_floor(rm.boundary, z0, palette::kSecondary, rnid);
        rnode.local_bounds = MeshBuilder::compute_mesh_bounds(rnode.mesh);
        scene_.upsert_node(std::move(rnode));

        const auto walls = MeshBuilder::build_perimeter_walls(
            rm.boundary, z0, rm.ceiling_height_m, 0.18, palette::kWallSlate,
            make_node_id(EntityKind::Wall, rm.room_id));
        if (!walls.empty()) {
            SceneNode wnode;
            wnode.node_id = make_node_id(EntityKind::Wall, rm.room_id);
            wnode.parent_id = rnid;
            wnode.entity = EntityRef{EntityKind::Wall, rm.room_id, 1U};
            wnode.layer = TwinLayer::Walls;
            wnode.floor_id = rm.floor_id;
            wnode.clippable = true;
            wnode.pickable = false;
            for (const auto& wm : walls) {
                const std::uint32_t base = static_cast<std::uint32_t>(wnode.mesh.vertices.size());
                wnode.mesh.vertices.insert(
                    wnode.mesh.vertices.end(), wm.vertices.begin(), wm.vertices.end());
                for (std::uint32_t idx : wm.indices) {
                    wnode.mesh.indices.push_back(base + idx);
                }
            }
            wnode.local_bounds = MeshBuilder::compute_mesh_bounds(wnode.mesh);
            scene_.upsert_node(std::move(wnode));
        }
    }

    for (const auto& dr : input.doors) {
        const auto fit = floor_map.find(dr.floor_id);
        const double z0 = (fit != floor_map.end()) ? fit->second.elevation_m : 0.0;
        const std::uint64_t dnid = make_node_id(EntityKind::Door, dr.door_id);
        ColorRgba c = dr.blocked ? palette::kDanger
                                 : (dr.closed ? palette::kWarning : palette::kPrimary);
        SceneNode dnode;
        dnode.node_id = dnid;
        dnode.parent_id = (fit != floor_map.end()) ? make_node_id(EntityKind::Floor, dr.floor_id)
                                                   : bldg_node_id;
        dnode.entity = EntityRef{EntityKind::Door, dr.door_id, 0U};
        dnode.layer = TwinLayer::Doors;
        dnode.floor_id = dr.floor_id;
        dnode.label = dr.label;
        dnode.mesh = MeshBuilder::build_door_portal(dr.position, z0, dr.width_m, 2.2, c, dnid);
        dnode.local_bounds = MeshBuilder::compute_mesh_bounds(dnode.mesh);
        scene_.upsert_node(std::move(dnode));
    }

    for (const auto& win : input.windows) {
        const auto fit = floor_map.find(win.floor_id);
        const double z0 = (fit != floor_map.end()) ? fit->second.elevation_m : 0.0;
        const std::uint64_t wnid = make_node_id(EntityKind::Window, win.window_id);
        SceneNode wnode;
        wnode.node_id = wnid;
        wnode.parent_id = (fit != floor_map.end()) ? make_node_id(EntityKind::Floor, win.floor_id)
                                                   : bldg_node_id;
        wnode.entity = EntityRef{EntityKind::Window, win.window_id, 0U};
        wnode.layer = TwinLayer::Windows;
        wnode.floor_id = win.floor_id;
        wnode.mesh = MeshBuilder::build_window_opening(
            win.position, z0, win.sill_height_m, win.width_m, 1.4,
            ColorRgba{0.35f, 0.72f, 0.92f, 0.65f}, wnid);
        wnode.local_bounds = MeshBuilder::compute_mesh_bounds(wnode.mesh);
        scene_.upsert_node(std::move(wnode));
    }

    for (const auto& st : input.staircases) {
        double z0 = 0.0;
        std::uint64_t fid = st.floor_ids.empty() ? 0U : st.floor_ids.front();
        if (const auto fit = floor_map.find(fid); fit != floor_map.end()) {
            z0 = fit->second.elevation_m;
        }
        const std::uint64_t snid = make_node_id(EntityKind::Staircase, st.stair_id);
        SceneNode snode;
        snode.node_id = snid;
        snode.parent_id = bldg_node_id;
        snode.entity = EntityRef{EntityKind::Staircase, st.stair_id, 0U};
        snode.layer = TwinLayer::Stairs;
        snode.floor_id = fid;
        snode.label = st.label;
        snode.mesh = MeshBuilder::build_staircase(
            st.position, z0, 3.2, st.width_m,
            st.blocked ? palette::kDanger : palette::kSuccess, snid);
        snode.local_bounds = MeshBuilder::compute_mesh_bounds(snode.mesh);
        scene_.upsert_node(std::move(snode));
    }

    for (const auto& el : input.elevators) {
        double z0 = 0.0;
        std::uint64_t fid = el.floor_ids.empty() ? 0U : el.floor_ids.front();
        if (const auto fit = floor_map.find(fid); fit != floor_map.end()) {
            z0 = fit->second.elevation_m;
        }
        const std::uint64_t enid = make_node_id(EntityKind::Elevator, el.elevator_id);
        SceneNode enode;
        enode.node_id = enid;
        enode.parent_id = bldg_node_id;
        enode.entity = EntityRef{EntityKind::Elevator, el.elevator_id, 0U};
        enode.layer = TwinLayer::Elevators;
        enode.floor_id = fid;
        enode.label = el.label;
        enode.mesh = MeshBuilder::build_elevator_shaft(
            el.position, z0, 3.5, el.width_m, el.depth_m,
            el.faulted ? palette::kWarning : palette::kMuted, enid);
        enode.local_bounds = MeshBuilder::compute_mesh_bounds(enode.mesh);
        scene_.upsert_node(std::move(enode));
    }

    for (const auto& er : input.escape_routes) {
        const std::uint64_t ernid = make_node_id(EntityKind::EscapeRoute, er.route_id);
        SceneNode ernode;
        ernode.node_id = ernid;
        ernode.parent_id = (floor_map.count(er.floor_id) > 0U)
                               ? make_node_id(EntityKind::Floor, er.floor_id)
                               : bldg_node_id;
        ernode.entity = EntityRef{EntityKind::EscapeRoute, er.route_id, 0U};
        ernode.layer = TwinLayer::EscapeRoutes;
        ernode.floor_id = er.floor_id;
        ernode.pickable = false;
        ernode.label = er.label;
        ernode.lines = MeshBuilder::build_escape_route_lines(er.points, palette::kEscapeGreen, ernid);
        if (!er.points.empty()) {
            ernode.local_bounds = spatial::BoundingVolume::from_points(er.points);
        }
        scene_.upsert_node(std::move(ernode));
    }

    scene_.update_world_transforms();
    camera_.fit_to_bounds(scene_.building_bounds());
}

void BuildingRenderer::update_sync_metadata(std::uint64_t bsm_version,
                                            bool degraded,
                                            std::string degraded_reason) {
    std::lock_guard<std::mutex> lock(mutex_);
    bsm_version_ = bsm_version;
    degraded_ = degraded;
    degraded_reason_ = std::move(degraded_reason);
}

bool BuildingRenderer::update_door_visual(std::uint64_t door_id, bool blocked, bool closed) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::uint64_t dnid = make_node_id(EntityKind::Door, door_id);
    auto opt = scene_.find_node(dnid);
    if (!opt.has_value()) {
        return false;
    }
    ColorRgba c = blocked ? palette::kDanger : (closed ? palette::kWarning : palette::kPrimary);
    for (auto& v : opt->mesh.vertices) {
        v.color = c;
    }
    scene_.upsert_node(std::move(*opt));
    return true;
}

bool BuildingRenderer::update_room_epistemic(std::uint64_t room_id, EpistemicVisualStatus epistemic) {
    std::lock_guard<std::mutex> lock(mutex_);
    return scene_.set_node_epistemic(make_node_id(EntityKind::Room, room_id), epistemic);
}

RayHit BuildingRenderer::pick_ray(const Ray3D& ray) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto cam_state = camera_.state();
    const auto nodes = scene_.all_nodes_snapshot();

    RayHit best;
    best.distance = std::numeric_limits<double>::max();

    for (const auto& node : nodes) {
        if (!node.visible || !node.pickable || node.mesh.empty()) {
            continue;
        }
        if (!layers_.is_layer_visible(node.layer) || !layers_.passes_floor_filter(node.floor_id)) {
            continue;
        }
        double aabb_t = 0.0;
        if (!ray_intersects_aabb(ray, node.world_bounds, aabb_t) || aabb_t > best.distance) {
            continue;
        }

        const auto& verts = node.mesh.vertices;
        const auto& idx = node.mesh.indices;
        for (std::size_t i = 0U; i + 2U < idx.size(); i += 3U) {
            const auto& v0 = verts[idx[i + 0U]];
            const auto& v1 = verts[idx[i + 1U]];
            const auto& v2 = verts[idx[i + 2U]];
            const geometry::Point3D p0 =
                node.world_transform.transform_point({v0.x, v0.y, v0.z});
            const geometry::Point3D p1 =
                node.world_transform.transform_point({v1.x, v1.y, v1.z});
            const geometry::Point3D p2 =
                node.world_transform.transform_point({v2.x, v2.y, v2.z});
            if (cam_state.section_active && node.clippable &&
                p0.z > cam_state.section_height_m && p1.z > cam_state.section_height_m &&
                p2.z > cam_state.section_height_m) {
                continue;
            }
            double tri_t = 0.0;
            if (ray_intersects_triangle(ray, p0, p1, p2, tri_t) && tri_t < best.distance) {
                best.hit = true;
                best.node_id = node.node_id;
                best.entity = node.entity;
                best.distance = tri_t;
                best.point = {
                    ray.origin.x + ray.direction.dx * tri_t,
                    ray.origin.y + ray.direction.dy * tri_t,
                    ray.origin.z + ray.direction.dz * tri_t};
                best.label = node.label;
            }
        }
    }
    return best;
}

RayHit BuildingRenderer::pick_screen_point(double ndc_x, double ndc_y) {
    const Ray3D ray = camera_.screen_ray(ndc_x, ndc_y);
    return pick_ray(ray);
}

std::shared_ptr<const RenderSnapshot> BuildingRenderer::render_frame(double dt_seconds) {
    const auto t0 = current_timestamp();
    auto snap = std::make_shared<RenderSnapshot>();

    {
        std::lock_guard<std::mutex> lock(mutex_);
        camera_.step_animation(dt_seconds);
        const auto cam_state = camera_.state();
        scene_.set_explosion_gap_m(cam_state.explosion_gap_m);
        scene_.update_world_transforms();

        const auto layer_state = layers_.snapshot();
        snap->frame_sequence = frame_seq_++;
        snap->building_id = building_id_;
        snap->bsm_version = bsm_version_;
        snap->map_revision = map_revision_;
        snap->generated_at = t0;
        snap->camera = cam_state;
        snap->matrices = camera_.matrices();
        snap->active_layer_mask = layer_state.visible_mask;
        snap->active_floor_filter = layer_state.active_floor_filter;
        snap->selected_node_id = scene_.selected_node_id();
        snap->degraded = degraded_;
        snap->degraded_reason = degraded_reason_;

        const auto nodes = scene_.all_nodes_snapshot();
        for (const auto& node : nodes) {
            if (node.node_id <= 1U) {
                continue;
            }
            if (!node.visible || !layers_.is_layer_visible(node.layer) ||
                !layers_.passes_floor_filter(node.floor_id)) {
                ++snap->stats.culled_nodes;
                continue;
            }
            ++snap->stats.visible_nodes;

            if (!node.mesh.empty()) {
                RenderMeshBatch batch;
                batch.node_id = node.node_id;
                batch.entity = node.entity;
                batch.layer = node.layer;
                batch.floor_id = node.floor_id;
                batch.selected = node.selected;
                batch.epistemic = node.epistemic;
                batch.world_bounds = node.world_bounds;

                const float layer_alpha = layers_.layer_opacity(node.layer);
                batch.mesh.vertices.reserve(node.mesh.vertices.size());
                for (auto v : node.mesh.vertices) {
                    const geometry::Point3D wp =
                        node.world_transform.transform_point({v.x, v.y, v.z});
                    v.x = static_cast<float>(wp.x);
                    v.y = static_cast<float>(wp.y);
                    v.z = static_cast<float>(wp.z);
                    ColorRgba c = LayerManager::apply_epistemic_override(v.color, node.epistemic);
                    if (node.selected) {
                        c = palette::kSelectedCyan;
                    }
                    c.a *= layer_alpha;
                    v.color = c;
                    batch.mesh.vertices.push_back(v);
                }

                // Section view horizontal Z-clipping at triangle granularity
                batch.mesh.indices.reserve(node.mesh.indices.size());
                for (std::size_t i = 0U; i + 2U < node.mesh.indices.size(); i += 3U) {
                    const std::uint32_t i0 = node.mesh.indices[i + 0U];
                    const std::uint32_t i1 = node.mesh.indices[i + 1U];
                    const std::uint32_t i2 = node.mesh.indices[i + 2U];
                    if (cam_state.section_active && node.clippable) {
                        const double max_z = std::max(
                            {static_cast<double>(batch.mesh.vertices[i0].z),
                             static_cast<double>(batch.mesh.vertices[i1].z),
                             static_cast<double>(batch.mesh.vertices[i2].z)});
                        if (max_z > cam_state.section_height_m) {
                            continue;
                        }
                    }
                    batch.mesh.indices.push_back(i0);
                    batch.mesh.indices.push_back(i1);
                    batch.mesh.indices.push_back(i2);
                }

                if (!batch.mesh.indices.empty()) {
                    snap->stats.total_vertices += batch.mesh.vertices.size();
                    snap->stats.total_triangles += batch.mesh.indices.size() / 3U;
                    snap->meshes.push_back(std::move(batch));
                }
            }

            for (auto ls : node.lines) {
                ls.start = node.world_transform.transform_point(ls.start);
                ls.end = node.world_transform.transform_point(ls.end);
                snap->lines.push_back(std::move(ls));
                ++snap->stats.total_lines;
            }

            if (!node.label.empty() && layers_.is_layer_visible(TwinLayer::Labels) &&
                (node.entity.kind == EntityKind::Room || node.entity.kind == EntityKind::Floor ||
                 node.entity.kind == EntityKind::Door || node.entity.kind == EntityKind::Staircase)) {
                TwinLabelItem lbl;
                lbl.node_id = node.node_id;
                lbl.floor_id = node.floor_id;
                lbl.world_position = node.world_bounds.valid
                                         ? node.world_bounds.center
                                         : node.world_transform.transform_point({0.0, 0.0, 0.0});
                lbl.text = node.label;
                lbl.epistemic = node.epistemic;
                lbl.color = LayerManager::apply_epistemic_override(palette::kText, node.epistemic);
                snap->labels.push_back(std::move(lbl));
            }
        }
    }

    const auto t1 = current_timestamp();
    snap->stats.frame_build_ns =
        (t1.nanoseconds() > t0.nanoseconds())
            ? static_cast<std::uint64_t>(t1.nanoseconds() - t0.nanoseconds())
            : 1ULL;

    {
        std::lock_guard<std::mutex> slock(snapshot_mutex_);
        latest_snapshot_ = snap;
    }
    return snap;
}

std::shared_ptr<const RenderSnapshot> BuildingRenderer::latest_snapshot() const {
    std::lock_guard<std::mutex> slock(snapshot_mutex_);
    return latest_snapshot_;
}

std::uint64_t BuildingRenderer::bsm_version() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return bsm_version_;
}

std::uint64_t BuildingRenderer::map_revision() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return map_revision_;
}

} // namespace firevision::digital_twin
