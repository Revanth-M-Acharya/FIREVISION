#include "firevision/building_state/building_queries.hpp"

#include <algorithm>
#include <map>

namespace firevision::building_state {

BuildingQueryEngine::BuildingQueryEngine(const StaticBuildingDigitalModel& static_dm,
                                         const WorldStateSnapshot& snapshot) noexcept
    : static_dm_(static_dm), snapshot_(snapshot) {}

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
    for (const auto& s : snapshot_.sensors) {
        if (s.id == id) {
            return wrap_item(s);
        }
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
    std::vector<SensorRegistrationRecord> matches;
    for (const auto& s : snapshot_.sensors) {
        if (box.contains(s.position)) {
            matches.push_back(s);
        }
    }
    std::sort(matches.begin(), matches.end(),
              [](const SensorRegistrationRecord& a, const SensorRegistrationRecord& b) {
                  return a.id < b.id;
              });
    return finalize_list(std::move(matches), opts);
}

} // namespace firevision::building_state
