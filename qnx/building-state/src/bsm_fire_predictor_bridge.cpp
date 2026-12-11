#include "firevision/building_state/bsm_fire_predictor_bridge.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace firevision::building_state {

namespace {

sensors::FireMaterialClass default_material_for_room(RoomType type) noexcept {
    switch (type) {
        case RoomType::StairLanding:
        case RoomType::Refuge:
            return sensors::FireMaterialClass::NonCombustible;
        case RoomType::Medical:
            return sensors::FireMaterialClass::FireRetardant;
        case RoomType::Storage:
        case RoomType::Mechanical:
        case RoomType::Utility:
            return sensors::FireMaterialClass::HighFuelLoad;
        case RoomType::Office:
        case RoomType::Lobby:
        case RoomType::Other:
        case RoomType::Unspecified:
            break;
    }
    return sensors::FireMaterialClass::StandardCommercial;
}

double distance_2d(const geometry::Point2D& a, const geometry::Point2D& b) noexcept {
    const double dx = a.x - b.x;
    const double dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

geometry::Point2D room_centroid(const RoomModel& r) noexcept {
    if (r.boundary.vertices.empty()) {
        return geometry::Point2D{0.0, 0.0};
    }
    double sx = 0.0;
    double sy = 0.0;
    for (const auto& p : r.boundary.vertices) {
        sx += p.x;
        sy += p.y;
    }
    const double n = static_cast<double>(r.boundary.vertices.size());
    return geometry::Point2D{sx / n, sy / n};
}

} // namespace

BsmFirePredictionBridge::BsmFirePredictionBridge(
    const WorldStateManager& world_manager,
    sensors::FireBehaviourPredictor& predictor,
    std::string bridge_id,
    bool auto_predict_on_fusion)
    : world_manager_(world_manager),
      predictor_(predictor),
      bridge_id_(bridge_id.empty() ? "bsm-fire-predictor-bridge" : std::move(bridge_id)),
      auto_predict_on_fusion_(auto_predict_on_fusion) {}

void BsmFirePredictionBridge::set_room_material(domain::ids::RoomId room_id,
                                                sensors::FireMaterialClass material) {
    std::lock_guard<std::mutex> lock(mutex_);
    material_overrides_[room_id] = material;
}

void BsmFirePredictionBridge::set_room_sprinkler_active(domain::ids::RoomId room_id, bool active) {
    std::lock_guard<std::mutex> lock(mutex_);
    sprinkler_overrides_[room_id] = active;
}

void BsmFirePredictionBridge::upsert_hvac_flow(sensors::HvacFlowInput hvac) {
    std::lock_guard<std::mutex> lock(mutex_);
    hvac_flows_[hvac.hvac_id] = std::move(hvac);
}

sensors::FirePredictionInput BsmFirePredictionBridge::build_input() const {
    const WorldStateSnapshot snap = world_manager_.snapshot();

    std::map<domain::ids::RoomId, sensors::FireMaterialClass> mat_map;
    std::map<domain::ids::RoomId, bool> spk_map;
    std::vector<sensors::HvacFlowInput> hvac_list;
    std::map<domain::ids::ZoneId, sensors::FusionZoneSummary> z_fusion;
    std::map<domain::ids::RoomId, sensors::FusionZoneSummary> r_fusion;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        mat_map = material_overrides_;
        spk_map = sprinkler_overrides_;
        z_fusion = zone_fusion_cache_;
        r_fusion = room_fusion_cache_;
        hvac_list.reserve(hvac_flows_.size());
        for (const auto& kv : hvac_flows_) {
            hvac_list.push_back(kv.second);
        }
    }

    std::map<domain::ids::FloorId, double> floor_heights;
    for (const auto& fl : snap.static_model.floors.floors) {
        floor_heights[fl.id] = fl.height.value() > 0.5 ? fl.height.value() : 3.0;
    }

    std::map<domain::ids::ZoneId, const EnvironmentalZoneCondition*> env_by_zone;
    for (const auto& zc : snap.environment.zone_conditions) {
        env_by_zone[zc.zone_id] = &zc;
    }

    std::map<domain::ids::ZoneId, double> hazard_by_zone;
    for (const auto& hz : snap.environment.hazard_regions) {
        if (hz.zone_id.is_valid()) {
            hazard_by_zone[hz.zone_id] = std::max(hazard_by_zone[hz.zone_id], hz.intensity);
        }
    }

    std::map<DoorId, DoorDynamicStatus> door_status_map;
    for (const auto& d : snap.dynamic_state.doors) {
        door_status_map[d.door_id] = d.status;
    }

    sensors::FirePredictionInput input;
    input.building_id = snap.building_id;
    input.predicted_at = snap.captured_at;
    input.hvac_units = std::move(hvac_list);

    std::map<domain::ids::RoomId, const RoomModel*> room_lookup;
    std::vector<const RoomModel*> stair_rooms;
    input.compartments.reserve(snap.static_model.rooms.rooms.size());

    for (const auto& r : snap.static_model.rooms.rooms) {
        room_lookup[r.id] = &r;
        if (r.type == RoomType::StairLanding) {
            stair_rooms.push_back(&r);
        }

        sensors::CompartmentFireInput c;
        c.room_id = r.id;
        c.floor_id = r.floor_id;
        c.zone_id = r.zone_id;
        c.label = r.label;
        const double area = r.compute_area().value();
        c.floor_area_sqm = area > 1.0 ? area : 20.0;
        c.ceiling_height_m = r.ceiling_height.value() > 0.5
                                 ? r.ceiling_height.value()
                                 : (floor_heights.count(r.floor_id) > 0U
                                        ? floor_heights[r.floor_id]
                                        : 3.0);

        const auto mit = mat_map.find(r.id);
        c.material_class =
            (mit != mat_map.end()) ? mit->second : default_material_for_room(r.type);
        c.refuge_or_stair = (r.type == RoomType::Refuge || r.type == RoomType::StairLanding);

        const auto sit = spk_map.find(r.id);
        if (sit != spk_map.end()) {
            c.sprinkler_active = sit->second;
        }

        // Apply environmental zone state + fusion overrides
        const auto ez = env_by_zone.find(r.zone_id);
        if (ez != env_by_zone.end() && ez->second != nullptr &&
            ez->second->meta.epistemic != EpistemicLabel::Unknown) {
            if (ez->second->temperature.value() >= 250.0) {
                c.initial_temperature_k = ez->second->temperature.value();
            }
            c.initial_smoke_density = std::max(0.0, ez->second->smoke_density.value());
            c.initial_co_ppm = std::max(0.0, ez->second->gas_concentration.value());
        }

        const auto hz_it = hazard_by_zone.find(r.zone_id);
        if (hz_it != hazard_by_zone.end()) {
            c.initial_fire_probability = std::max(c.initial_fire_probability, hz_it->second);
        }

        const auto zf_it = z_fusion.find(r.zone_id);
        if (zf_it != z_fusion.end()) {
            const auto& fs = zf_it->second;
            c.initial_temperature_k = std::max(c.initial_temperature_k, fs.estimated_temperature_kelvin);
            c.initial_smoke_density = std::max(c.initial_smoke_density, fs.estimated_smoke_density);
            c.initial_co_ppm = std::max(c.initial_co_ppm, fs.estimated_co_ppm);
            c.initial_fire_probability = std::max(c.initial_fire_probability, fs.fire_probability);
        }

        const auto rf_it = r_fusion.find(r.id);
        if (rf_it != r_fusion.end()) {
            const auto& fs = rf_it->second;
            c.initial_temperature_k = fs.estimated_temperature_kelvin;
            c.initial_smoke_density = fs.estimated_smoke_density;
            c.initial_co_ppm = fs.estimated_co_ppm;
            c.initial_fire_probability = fs.fire_probability;
        }

        input.compartments.push_back(std::move(c));
    }

    // Doors linking rooms (direct or mapped adjacent spaces)
    std::uint64_t next_link_id = 1U;
    for (const auto& d : snap.static_model.infrastructure.doors) {
        if (d.space_a.kind != SpaceKind::Room || d.space_b.kind != SpaceKind::Room) {
            continue;
        }
        sensors::OpeningVentilationInput op;
        op.link_id = d.id.value();
        op.from_room_id = domain::ids::RoomId(d.space_a.id);
        op.to_room_id = domain::ids::RoomId(d.space_b.id);
        op.is_door = true;
        op.fire_rated = d.fire_rated;
        op.width_m = d.width.value() > 0.2 ? d.width.value() : 1.0;
        op.height_m = 2.1;

        const auto dyn_it = door_status_map.find(d.id);
        if (dyn_it != door_status_map.end()) {
            op.breached = (dyn_it->second == DoorDynamicStatus::Breached);
            op.is_open = (dyn_it->second == DoorDynamicStatus::Open || op.breached);
        } else {
            op.is_open = !d.fire_rated;
        }

        const auto ra = room_lookup.find(op.from_room_id);
        const auto rb = room_lookup.find(op.to_room_id);
        if (ra != room_lookup.end() && rb != room_lookup.end()) {
            op.distance_m = std::max(1.0, distance_2d(room_centroid(*ra->second),
                                                      room_centroid(*rb->second)));
        }
        input.openings.push_back(std::move(op));
    }

    // Corridor room-to-room connectivity
    for (const auto& cor : snap.static_model.infrastructure.corridors) {
        for (std::size_t i = 0U; i + 1U < cor.connected_rooms.size(); ++i) {
            sensors::OpeningVentilationInput op;
            op.link_id = 100000U + (next_link_id++);
            op.from_room_id = cor.connected_rooms[i];
            op.to_room_id = cor.connected_rooms[i + 1U];
            op.is_corridor_link = true;
            op.width_m = cor.width.value() > 0.5 ? cor.width.value() : 1.8;
            op.height_m = 2.6;
            op.is_open = true;
            const auto ra = room_lookup.find(op.from_room_id);
            const auto rb = room_lookup.find(op.to_room_id);
            if (ra != room_lookup.end() && rb != room_lookup.end()) {
                op.distance_m = std::max(1.5, distance_2d(room_centroid(*ra->second),
                                                          room_centroid(*rb->second)));
            }
            input.openings.push_back(std::move(op));
        }
    }

    // Exterior windows
    for (const auto& w : snap.static_model.infrastructure.windows) {
        if (!w.room_id.is_valid()) {
            continue;
        }
        sensors::OpeningVentilationInput op;
        op.link_id = 200000U + w.id.value();
        op.from_room_id = w.room_id;
        op.is_window = true;
        op.is_exterior = true;
        op.width_m = w.width.value() > 0.2 ? w.width.value() : 1.2;
        op.height_m = 1.4;
        op.is_open = w.egress_capable;
        input.openings.push_back(std::move(op));
    }

    // Vertical staircase links between stair landing rooms across connected floors
    for (const auto& sc : snap.static_model.infrastructure.staircases) {
        std::vector<const RoomModel*> landings;
        for (const auto* sr : stair_rooms) {
            for (const auto fid : sc.connected_floors) {
                if (sr->floor_id == fid) {
                    landings.push_back(sr);
                    break;
                }
            }
        }
        for (std::size_t i = 0U; i + 1U < landings.size(); ++i) {
            sensors::OpeningVentilationInput op;
            op.link_id = 300000U + (next_link_id++);
            op.from_room_id = landings[i]->id;
            op.to_room_id = landings[i + 1U]->id;
            op.is_stair_vertical = true;
            op.fire_rated = sc.enclosed;
            op.width_m = sc.width.value() > 0.5 ? sc.width.value() : 1.4;
            op.height_m = 2.5;
            op.is_open = !sc.enclosed;
            op.distance_m = 4.0;
            input.openings.push_back(std::move(op));
        }
    }

    return input;
}

core::Result<sensors::FirePredictionResult> BsmFirePredictionBridge::predict_now() {
    const auto input = build_input();
    auto res = predictor_.predict_and_notify(input);
    if (res.ok()) {
        predictions_triggered_.fetch_add(1U, std::memory_order_relaxed);
    }
    return res;
}

core::Status BsmFirePredictionBridge::on_fusion_updated(
    const sensors::FusionZoneSummary& summary) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (summary.scope.room_id.is_valid()) {
            room_fusion_cache_[summary.scope.room_id] = summary;
        }
        if (summary.scope.zone_id.is_valid()) {
            zone_fusion_cache_[summary.scope.zone_id] = summary;
        }
    }
    if (auto_predict_on_fusion_) {
        auto res = predict_now();
        return res.status();
    }
    return core::Status::success();
}

std::uint64_t BsmFirePredictionBridge::predictions_triggered() const noexcept {
    return predictions_triggered_.load(std::memory_order_relaxed);
}

} // namespace firevision::building_state
