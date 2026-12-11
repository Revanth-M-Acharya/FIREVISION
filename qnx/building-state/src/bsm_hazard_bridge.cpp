#include "firevision/building_state/bsm_hazard_bridge.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace firevision::building_state {

namespace {

sensors::FireMaterialClass map_material(RoomType type) noexcept {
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

} // namespace

BsmHazardBridge::BsmHazardBridge(const WorldStateManager& world_manager,
                                 sensors::HazardEngine& hazard_engine,
                                 std::string bridge_id)
    : world_manager_(world_manager),
      hazard_engine_(hazard_engine),
      bridge_id_(bridge_id.empty() ? "bsm-hazard-bridge" : std::move(bridge_id)) {}

sensors::DeliveryAck BsmHazardBridge::on_sensor_event(const sensors::SensorEvent& event) {
    if (!event.sensor_id.is_valid()) {
        return sensors::DeliveryAck{event.event_id, bridge_id_, false, "Invalid SensorId"};
    }
    if (!event.sample.has_value() || !event.building_mapping.room_id.is_valid()) {
        return sensors::DeliveryAck{event.event_id, bridge_id_, true, "No room sample mapped"};
    }

    const auto& s = *event.sample;
    const auto rid = event.building_mapping.room_id;
    std::lock_guard<std::mutex> lock(mutex_);
    auto& u = room_utilities_[rid];

    switch (event.sensor_type) {
        case sensors::UniversalSensorType::Gas:
            u.gas_ppm = std::max(0.0, s.calibrated_value);
            break;
        case sensors::UniversalSensorType::Water:
            u.water_flow_l_per_min = std::max(0.0, s.calibrated_value);
            u.water_depth_m = std::max(0.0, s.calibrated_value / 600.0);
            break;
        case sensors::UniversalSensorType::Pressure:
            u.pressure_delta_pa = s.calibrated_value - 101325.0;
            break;
        case sensors::UniversalSensorType::Power:
            u.electrical_power_w = std::max(0.0, s.calibrated_value);
            u.power_faulted =
                (event.health == sensors::SensorHealth::Faulted ||
                 s.quality == sensors::SensorDataQuality::OutOfRange);
            break;
        case sensors::UniversalSensorType::UPS:
            u.ups_percent = std::min(100.0, std::max(0.0, s.calibrated_value));
            break;
        case sensors::UniversalSensorType::Sprinkler:
            u.sprinkler_active = (s.binary_state || s.calibrated_value >= 0.5);
            break;
        default:
            break;
    }
    return sensors::DeliveryAck{event.event_id, bridge_id_, true, {}};
}

core::Status BsmHazardBridge::on_fusion_updated(const sensors::FusionZoneSummary& summary) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (summary.scope.room_id.is_valid()) {
        room_fusion_[summary.scope.room_id] = summary;
    }
    if (summary.scope.zone_id.is_valid()) {
        zone_fusion_[summary.scope.zone_id] = summary;
    }
    return core::Status::success();
}

core::Status BsmHazardBridge::on_fire_prediction_updated(
    const sensors::FirePredictionResult& result) {
    std::lock_guard<std::mutex> lock(mutex_);
    latest_prediction_ = result;
    return core::Status::success();
}

core::Status BsmHazardBridge::on_occupancy_updated(
    const sensors::OccupancyIntelligenceSnapshot& snapshot) {
    std::lock_guard<std::mutex> lock(mutex_);
    latest_occupancy_ = snapshot;
    return core::Status::success();
}

std::vector<sensors::RoomHazardInput> BsmHazardBridge::build_room_inputs() const {
    const WorldStateSnapshot snap = world_manager_.snapshot();

    std::map<domain::ids::RoomId, RoomUtilityTelemetry> util_copy;
    std::map<domain::ids::ZoneId, sensors::FusionZoneSummary> zf_copy;
    std::map<domain::ids::RoomId, sensors::FusionZoneSummary> rf_copy;
    std::optional<sensors::FirePredictionResult> pred_copy;
    std::optional<sensors::OccupancyIntelligenceSnapshot> occ_copy;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        util_copy = room_utilities_;
        zf_copy = zone_fusion_;
        rf_copy = room_fusion_;
        pred_copy = latest_prediction_;
        occ_copy = latest_occupancy_;
    }

    std::map<domain::ids::FloorId, double> floor_heights;
    for (const auto& fl : snap.static_model.floors.floors) {
        floor_heights[fl.id] = fl.height.value() > 0.5 ? fl.height.value() : 3.0;
    }

    std::map<domain::ids::ZoneId, const EnvironmentalZoneCondition*> env_by_zone;
    for (const auto& zc : snap.environment.zone_conditions) {
        env_by_zone[zc.zone_id] = &zc;
    }

    // Track blocked/locked doors attached to each room
    std::map<DoorId, DoorDynamicStatus> door_dyn;
    for (const auto& ds : snap.dynamic_state.doors) {
        door_dyn[ds.door_id] = ds.status;
    }
    std::map<domain::ids::RoomId, bool> room_blocked;
    for (const auto& dm : snap.static_model.infrastructure.doors) {
        const auto dit = door_dyn.find(dm.id);
        if (dit != door_dyn.end() &&
            (dit->second == DoorDynamicStatus::Blocked ||
             dit->second == DoorDynamicStatus::Locked)) {
            if (dm.space_a.kind == SpaceKind::Room) {
                room_blocked[domain::ids::RoomId(dm.space_a.id)] = true;
            }
            if (dm.space_b.kind == SpaceKind::Room) {
                room_blocked[domain::ids::RoomId(dm.space_b.id)] = true;
            }
        }
    }

    const sensors::HorizonSpreadPrediction* h1m =
        pred_copy.has_value() ? pred_copy->horizon_prediction(sensors::PredictionHorizon::OneMinute)
                              : nullptr;

    std::vector<sensors::RoomHazardInput> out;
    out.reserve(snap.static_model.rooms.rooms.size());

    for (const auto& rm : snap.static_model.rooms.rooms) {
        sensors::RoomHazardInput in;
        in.building_id = snap.building_id;
        in.floor_id = rm.floor_id;
        in.zone_id = rm.zone_id;
        in.room_id = rm.id;
        in.label = rm.label;
        in.material_class = map_material(rm.type);
        const double area = rm.compute_area().value();
        in.floor_area_sqm = area > 1.0 ? area : 20.0;
        in.ceiling_height_m = rm.ceiling_height.value() > 0.5
                                  ? rm.ceiling_height.value()
                                  : (floor_heights.count(rm.floor_id) > 0U
                                         ? floor_heights[rm.floor_id]
                                         : 3.0);
        in.refuge_or_stair = (rm.type == RoomType::Refuge || rm.type == RoomType::StairLanding);
        in.egress_blocked = room_blocked[rm.id];

        const auto ez = env_by_zone.find(rm.zone_id);
        if (ez != env_by_zone.end() && ez->second != nullptr &&
            ez->second->meta.epistemic != EpistemicLabel::Unknown) {
            if (ez->second->temperature.value() >= 250.0) {
                in.temperature_k = ez->second->temperature.value();
            }
            in.smoke_density = std::max(0.0, ez->second->smoke_density.value());
            in.co_ppm = std::max(0.0, ez->second->gas_concentration.value());
        }

        const auto uit = util_copy.find(rm.id);
        if (uit != util_copy.end()) {
            in.gas_ppm = uit->second.gas_ppm;
            in.water_flow_l_per_min = uit->second.water_flow_l_per_min;
            in.water_depth_m = uit->second.water_depth_m;
            in.pressure_delta_pa = uit->second.pressure_delta_pa;
            in.electrical_power_w = uit->second.electrical_power_w;
            in.power_faulted = uit->second.power_faulted;
            in.ups_percent = uit->second.ups_percent;
            in.sprinkler_active = uit->second.sprinkler_active;
        }

        const auto rf_it = rf_copy.find(rm.id);
        const auto zf_it = zf_copy.find(rm.zone_id);
        if (rf_it != rf_copy.end()) {
            const auto& fs = rf_it->second;
            in.temperature_k = std::max(in.temperature_k, fs.estimated_temperature_kelvin);
            in.smoke_density = std::max(in.smoke_density, fs.estimated_smoke_density);
            in.co_ppm = std::max(in.co_ppm, fs.estimated_co_ppm);
            in.fusion_fire_probability = fs.fire_probability;
            in.fusion_confidence = fs.fire_confidence;
        } else if (zf_it != zf_copy.end()) {
            const auto& fs = zf_it->second;
            in.temperature_k = std::max(in.temperature_k, fs.estimated_temperature_kelvin);
            in.smoke_density = std::max(in.smoke_density, fs.estimated_smoke_density);
            in.co_ppm = std::max(in.co_ppm, fs.estimated_co_ppm);
            in.fusion_fire_probability = fs.fire_probability;
            in.fusion_confidence = fs.fire_confidence;
        }

        if (h1m != nullptr) {
            const auto* rp = h1m->find_room(rm.id);
            if (rp != nullptr) {
                in.predicted_temperature_k = rp->predicted_temperature_k;
                in.predicted_smoke_density = rp->predicted_smoke_density;
                in.predicted_heat_flux_kw_m2 = rp->predicted_heat_flux_kw_m2;
                in.flashover_risk = rp->flashover_risk;
                in.fire_arrival_time_s = rp->arrival_time_s;
            }
        }

        // Aggregate occupancy intelligence matching room_id (or zone_id fallback)
        if (occ_copy.has_value()) {
            for (const auto& t : occ_copy->tracks) {
                if (t.evacuated) {
                    continue;
                }
                const bool match =
                    (t.room_id.is_valid() && t.room_id == rm.id) ||
                    (!t.room_id.is_valid() && t.zone_id.is_valid() && t.zone_id == rm.zone_id);
                if (!match) {
                    continue;
                }
                if (t.role == sensors::TrackedPersonRole::Firefighter) {
                    in.firefighter_count += t.group_count;
                } else {
                    in.occupant_count += t.group_count;
                    if (sensors::is_vulnerable_role(t.role)) {
                        in.vulnerable_occupants += t.group_count;
                    }
                    if (t.movement_state == sensors::MovementState::Stalled ||
                        t.movement_state == sensors::MovementState::Trapped) {
                        in.stalled_or_trapped += t.group_count;
                    }
                    in.max_occupant_priority =
                        std::max(in.max_occupant_priority, t.evacuation_priority_score);
                }
            }
        } else {
            // Fall back to BSM dynamic occupants/firefighters on matching zone/floor
            for (const auto& o : snap.dynamic_state.occupants) {
                if (o.floor_id == rm.floor_id &&
                    (!o.zone_id.is_valid() || o.zone_id == rm.zone_id)) {
                    in.occupant_count += o.estimated_count;
                    if (o.mobility_impaired) {
                        in.vulnerable_occupants += o.estimated_count;
                    }
                }
            }
            for (const auto& ff : snap.dynamic_state.firefighters) {
                if (ff.floor_id == rm.floor_id &&
                    (!ff.zone_id.is_valid() || ff.zone_id == rm.zone_id)) {
                    ++in.firefighter_count;
                }
            }
        }

        out.push_back(std::move(in));
    }
    return out;
}

core::Result<sensors::BuildingHazardSnapshot> BsmHazardBridge::evaluate_now() {
    const auto inputs = build_room_inputs();
    const auto snap = world_manager_.snapshot();
    auto res = hazard_engine_.evaluate_building(snap.building_id, inputs, snap.captured_at);
    if (res.ok()) {
        evaluations_triggered_.fetch_add(1U, std::memory_order_relaxed);
    }
    return res;
}

std::uint64_t BsmHazardBridge::evaluations_triggered() const noexcept {
    return evaluations_triggered_.load(std::memory_order_relaxed);
}

} // namespace firevision::building_state
