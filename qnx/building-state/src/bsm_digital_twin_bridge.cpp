#include "firevision/building_state/bsm_digital_twin_bridge.hpp"

#include <algorithm>
#include <map>
#include <utility>

namespace firevision::building_state {

namespace {

double floor_elevation(const StaticBuildingModel& m, domain::ids::FloorId fid) noexcept {
    for (const auto& f : m.floors.floors) {
        if (f.id == fid) {
            return f.elevation.value();
        }
    }
    return 0.0;
}

std::vector<geometry::Point2D> build_footprint_from_rooms(const StaticBuildingModel& m,
                                                          domain::ids::FloorId fid) {
    bool any = false;
    double x0 = 0.0;
    double y0 = 0.0;
    double x1 = 0.0;
    double y1 = 0.0;
    for (const auto& r : m.rooms.rooms) {
        if (r.floor_id != fid) {
            continue;
        }
        for (const auto& p : r.boundary.vertices) {
            if (!any) {
                x0 = x1 = p.x;
                y0 = y1 = p.y;
                any = true;
            } else {
                x0 = std::min(x0, p.x);
                y0 = std::min(y0, p.y);
                x1 = std::max(x1, p.x);
                y1 = std::max(y1, p.y);
            }
        }
    }
    if (!any) {
        return {{0.0, 0.0}, {20.0, 0.0}, {20.0, 20.0}, {0.0, 20.0}};
    }
    return {{x0 - 0.5, y0 - 0.5}, {x1 + 0.5, y0 - 0.5}, {x1 + 0.5, y1 + 0.5}, {x0 - 0.5, y1 + 0.5}};
}

} // namespace

BsmDigitalTwinBridge::BsmDigitalTwinBridge(const WorldStateManager& world_manager,
                                           digital_twin::BuildingRenderer& renderer,
                                           std::string bridge_id)
    : world_manager_(world_manager),
      renderer_(renderer),
      bridge_id_(bridge_id.empty() ? "bsm-digital-twin-bridge" : std::move(bridge_id)) {}

digital_twin::BuildingGeometryInput BsmDigitalTwinBridge::build_geometry_input(
    const WorldStateSnapshot& ws) {
    const auto& m = ws.static_model;
    digital_twin::BuildingGeometryInput in;
    in.building_id = ws.building_id.value();
    in.building_name = m.identity.name;
    in.map_revision = ws.map_revision;
    in.bsm_version = ws.bsm_version;
    in.degraded = ws.degraded;
    in.degraded_reason = ws.degraded_reason;

    std::uint32_t fidx = 0U;
    for (const auto& f : m.floors.floors) {
        digital_twin::BuildingFloorSpec fs;
        fs.floor_id = f.id.value();
        fs.floor_index = fidx++;
        fs.elevation_m = f.elevation.value();
        fs.floor_height_m = f.height.value() > 0.5 ? f.height.value() : 3.2;
        fs.label = f.label;
        fs.footprint = build_footprint_from_rooms(m, f.id);
        in.floors.push_back(std::move(fs));
    }

    for (const auto& r : m.rooms.rooms) {
        digital_twin::BuildingRoomSpec rs;
        rs.room_id = r.id.value();
        rs.floor_id = r.floor_id.value();
        rs.label = r.label;
        rs.ceiling_height_m = r.ceiling_height.value() > 0.5 ? r.ceiling_height.value() : 3.0;
        rs.boundary = r.boundary.vertices;
        rs.epistemic = ws.degraded ? digital_twin::EpistemicVisualStatus::Stale
                                   : digital_twin::EpistemicVisualStatus::Known;
        in.rooms.push_back(std::move(rs));
    }

    std::map<std::uint64_t, DoorDynamicStatus> door_dyn;
    for (const auto& ds : ws.dynamic_state.doors) {
        door_dyn[ds.door_id.value()] = ds.status;
    }

    for (const auto& d : m.infrastructure.doors) {
        digital_twin::BuildingDoorSpec ds;
        ds.door_id = d.id.value();
        ds.floor_id = d.floor_id.value();
        ds.position = d.position;
        ds.width_m = d.width.value();
        ds.fire_rated = d.fire_rated;
        ds.label = d.label;
        if (const auto it = door_dyn.find(d.id.value()); it != door_dyn.end()) {
            ds.blocked = (it->second == DoorDynamicStatus::Blocked);
            ds.closed = (it->second == DoorDynamicStatus::Closed ||
                         it->second == DoorDynamicStatus::Locked);
        }
        in.doors.push_back(std::move(ds));
    }

    for (const auto& w : m.infrastructure.windows) {
        digital_twin::BuildingWindowSpec wspec;
        wspec.window_id = w.id.value();
        wspec.floor_id = w.floor_id.value();
        wspec.position = w.position;
        wspec.width_m = w.width.value();
        wspec.sill_height_m = w.sill_height.value();
        wspec.egress_capable = w.egress_capable;
        in.windows.push_back(std::move(wspec));
    }

    for (const auto& st : m.infrastructure.staircases) {
        digital_twin::BuildingStairSpec ss;
        ss.stair_id = st.id.value();
        for (const auto& fid : st.connected_floors) {
            ss.floor_ids.push_back(fid.value());
        }
        ss.position = st.position;
        ss.width_m = st.width.value();
        ss.enclosed = st.enclosed;
        ss.label = st.label;
        in.staircases.push_back(std::move(ss));
    }

    for (const auto& el : m.infrastructure.elevators) {
        digital_twin::BuildingElevatorSpec es;
        es.elevator_id = el.id.value();
        for (const auto& fid : el.served_floors) {
            es.floor_ids.push_back(fid.value());
        }
        es.position = el.position;
        es.width_m = el.cab_size.width.value();
        es.depth_m = el.cab_size.height.value();
        es.fire_service_capable = el.firefighter_service_capable;
        es.label = el.label;
        in.elevators.push_back(std::move(es));
    }

    // Seed static corridor-to-exit escape route preview polylines
    std::uint64_t route_seq = 1U;
    for (const auto& corr : m.infrastructure.corridors) {
        const double z = floor_elevation(m, corr.floor_id) + 0.15;
        digital_twin::BuildingEscapeRouteSpec er;
        er.route_id = route_seq++;
        er.floor_id = corr.floor_id.value();
        er.label = corr.label;
        er.points = {{corr.centerline.start.x, corr.centerline.start.y, z},
                     {corr.centerline.end.x, corr.centerline.end.y, z}};
        in.escape_routes.push_back(std::move(er));
    }

    return in;
}

core::Status BsmDigitalTwinBridge::sync_now() {
    // Never hold WorldStateManager lock while updating BuildingRenderer.
    const WorldStateSnapshot ws = world_manager_.snapshot();

    std::lock_guard<std::mutex> lock(mutex_);
    if (has_synced_ && ws.bsm_version <= last_bsm_version_ &&
        ws.map_revision == last_map_revision_) {
        return core::Status::success();
    }

    const bool first_or_map_changed = (!has_synced_ || ws.map_revision != last_map_revision_);
    const bool gap_detected = (has_synced_ && ws.bsm_version > last_bsm_version_ + 1U);

    if (first_or_map_changed || gap_detected) {
        if (gap_detected) {
            resync_gaps_.fetch_add(1U, std::memory_order_relaxed);
        }
        renderer_.load_building(build_geometry_input(ws));
        full_rebuilds_.fetch_add(1U, std::memory_order_relaxed);
    } else {
        renderer_.update_sync_metadata(ws.bsm_version, ws.degraded, ws.degraded_reason);
        for (const auto& ds : ws.dynamic_state.doors) {
            const bool blocked = (ds.status == DoorDynamicStatus::Blocked);
            const bool closed =
                (ds.status == DoorDynamicStatus::Closed || ds.status == DoorDynamicStatus::Locked);
            (void)renderer_.update_door_visual(ds.door_id.value(), blocked, closed);
        }
        if (ws.degraded) {
            for (const auto& r : ws.static_model.rooms.rooms) {
                (void)renderer_.update_room_epistemic(
                    r.id.value(), digital_twin::EpistemicVisualStatus::Stale);
            }
        }
    }

    has_synced_ = true;
    last_bsm_version_ = ws.bsm_version;
    last_map_revision_ = ws.map_revision;
    sync_count_.fetch_add(1U, std::memory_order_relaxed);
    return core::Status::success();
}

core::Status BsmDigitalTwinBridge::sync_floor_renderer(
    digital_twin::FloorRenderer& floor_renderer) const {
    const WorldStateSnapshot ws = world_manager_.snapshot();
    const auto geom = build_geometry_input(ws);

    for (const auto& fl : geom.floors) {
        std::vector<digital_twin::BuildingRoomSpec> frooms;
        for (const auto& rm : geom.rooms) {
            if (rm.floor_id == fl.floor_id) {
                frooms.push_back(rm);
            }
        }
        floor_renderer.configure_floor(fl, std::move(frooms));

        for (const auto& dr : geom.doors) {
            if (dr.floor_id == fl.floor_id) {
                digital_twin::FloorPortalState p;
                p.id = dr.door_id;
                p.position = dr.position;
                p.width_m = dr.width_m;
                p.label = dr.label;
                p.door_state = dr.blocked
                                   ? digital_twin::DoorVisualState::Blocked
                                   : (dr.closed ? digital_twin::DoorVisualState::Closed
                                                : digital_twin::DoorVisualState::Open);
                floor_renderer.set_door_state(fl.floor_id, p);
            }
        }

        for (const auto& w : geom.windows) {
            if (w.floor_id == fl.floor_id) {
                digital_twin::FloorPortalState p;
                p.id = w.window_id;
                p.position = w.position;
                p.width_m = w.width_m;
                p.window_state = digital_twin::WindowVisualState::Intact;
                floor_renderer.set_window_state(fl.floor_id, p);
            }
        }

        std::vector<digital_twin::FloorNavEdgeSpec> nav_edges;
        for (const auto& er : geom.escape_routes) {
            if (er.floor_id == fl.floor_id && er.points.size() >= 2U) {
                digital_twin::FloorNavEdgeSpec ne;
                ne.edge_id = er.route_id;
                ne.from = {er.points.front().x, er.points.front().y};
                ne.to = {er.points.back().x, er.points.back().y};
                ne.stair_connection = false;
                ne.blocked = false;
                ne.label = er.label;
                nav_edges.push_back(std::move(ne));
            }
        }
        for (const auto& st : geom.staircases) {
            if (std::find(st.floor_ids.begin(), st.floor_ids.end(), fl.floor_id) !=
                st.floor_ids.end()) {
                digital_twin::FloorNavEdgeSpec ne;
                ne.edge_id = 100000ULL + st.stair_id;
                ne.from = st.position;
                ne.to = st.position;
                ne.stair_connection = true;
                ne.blocked = st.blocked;
                ne.label = st.label;
                nav_edges.push_back(std::move(ne));
            }
        }
        floor_renderer.set_nav_edges(fl.floor_id, std::move(nav_edges));
    }

    return core::Status::success();
}

std::uint64_t BsmDigitalTwinBridge::last_synced_bsm_version() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return last_bsm_version_;
}

std::uint64_t BsmDigitalTwinBridge::last_synced_map_revision() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return last_map_revision_;
}

std::uint64_t BsmDigitalTwinBridge::sync_count() const noexcept {
    return sync_count_.load(std::memory_order_relaxed);
}

std::uint64_t BsmDigitalTwinBridge::full_rebuilds() const noexcept {
    return full_rebuilds_.load(std::memory_order_relaxed);
}

std::uint64_t BsmDigitalTwinBridge::resync_gaps() const noexcept {
    return resync_gaps_.load(std::memory_order_relaxed);
}

} // namespace firevision::building_state
