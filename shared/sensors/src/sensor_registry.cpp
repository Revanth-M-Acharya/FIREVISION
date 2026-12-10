#include "firevision/sensors/sensor_registry.hpp"

#include <cmath>
#include <mutex>

namespace firevision::sensors {

UniversalSensorRegistry::UniversalSensorRegistry(std::size_t max_capacity)
    : max_capacity_(max_capacity == 0U ? kMaxUniversalSensors : max_capacity) {}

core::Status UniversalSensorRegistry::register_sensor(std::shared_ptr<ISensor> sensor) {
    if (!sensor) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Cannot register null sensor instance");
    }
    const domain::ids::SensorId sid = sensor->id();
    if (!sid.is_valid()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Sensor id must be non-zero");
    }
    std::unique_lock<std::shared_mutex> lock(rw_mutex_);
    if (sensors_.find(sid) != sensors_.end()) {
        return core::Status::failure(core::ErrorCode::AlreadyExists,
                                     "Sensor already registered: id=" +
                                         std::to_string(sid.value()));
    }
    if (sensors_.size() >= max_capacity_) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "UniversalSensorRegistry capacity reached");
    }
    sensors_.emplace(sid, std::move(sensor));
    return core::Status::success();
}

core::Status UniversalSensorRegistry::unregister_sensor(domain::ids::SensorId id) {
    std::unique_lock<std::shared_mutex> lock(rw_mutex_);
    const auto it = sensors_.find(id);
    if (it == sensors_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "Sensor not found: id=" + std::to_string(id.value()));
    }
    sensors_.erase(it);
    return core::Status::success();
}

void UniversalSensorRegistry::clear() {
    std::unique_lock<std::shared_mutex> lock(rw_mutex_);
    sensors_.clear();
}

bool UniversalSensorRegistry::contains(domain::ids::SensorId id) const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    return sensors_.find(id) != sensors_.end();
}

std::size_t UniversalSensorRegistry::size() const noexcept {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    return sensors_.size();
}

core::Result<std::shared_ptr<ISensor>> UniversalSensorRegistry::find_by_id(
    domain::ids::SensorId id) const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    const auto it = sensors_.find(id);
    if (it == sensors_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "Sensor not registered: id=" + std::to_string(id.value()));
    }
    return it->second;
}

std::vector<std::shared_ptr<ISensor>> UniversalSensorRegistry::find_by_type(
    UniversalSensorType type) const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    std::vector<std::shared_ptr<ISensor>> out;
    for (const auto& [sid, ptr] : sensors_) {
        (void)sid;
        if (ptr->type() == type) {
            out.push_back(ptr);
        }
    }
    return out;
}

std::vector<std::shared_ptr<ISensor>> UniversalSensorRegistry::find_by_building(
    domain::ids::BuildingId building_id) const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    std::vector<std::shared_ptr<ISensor>> out;
    for (const auto& [sid, ptr] : sensors_) {
        (void)sid;
        if (ptr->descriptor().building_mapping.building_id == building_id) {
            out.push_back(ptr);
        }
    }
    return out;
}

std::vector<std::shared_ptr<ISensor>> UniversalSensorRegistry::find_by_floor(
    domain::ids::FloorId floor_id) const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    std::vector<std::shared_ptr<ISensor>> out;
    for (const auto& [sid, ptr] : sensors_) {
        (void)sid;
        if (ptr->descriptor().building_mapping.floor_id == floor_id) {
            out.push_back(ptr);
        }
    }
    return out;
}

std::vector<std::shared_ptr<ISensor>> UniversalSensorRegistry::find_by_zone(
    domain::ids::ZoneId zone_id) const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    std::vector<std::shared_ptr<ISensor>> out;
    for (const auto& [sid, ptr] : sensors_) {
        (void)sid;
        if (ptr->descriptor().building_mapping.zone_id == zone_id) {
            out.push_back(ptr);
        }
    }
    return out;
}

std::vector<std::shared_ptr<ISensor>> UniversalSensorRegistry::find_by_room(
    domain::ids::RoomId room_id) const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    std::vector<std::shared_ptr<ISensor>> out;
    for (const auto& [sid, ptr] : sensors_) {
        (void)sid;
        if (ptr->descriptor().building_mapping.room_id == room_id) {
            out.push_back(ptr);
        }
    }
    return out;
}

std::vector<std::shared_ptr<ISensor>> UniversalSensorRegistry::find_by_health(
    SensorHealth health) const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    std::vector<std::shared_ptr<ISensor>> out;
    for (const auto& [sid, ptr] : sensors_) {
        (void)sid;
        if (ptr->health() == health) {
            out.push_back(ptr);
        }
    }
    return out;
}

std::vector<std::shared_ptr<ISensor>> UniversalSensorRegistry::find_by_status(
    SensorOperationalStatus status) const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    std::vector<std::shared_ptr<ISensor>> out;
    for (const auto& [sid, ptr] : sensors_) {
        (void)sid;
        if (ptr->status() == status) {
            out.push_back(ptr);
        }
    }
    return out;
}

std::vector<std::shared_ptr<ISensor>> UniversalSensorRegistry::find_within_radius(
    const geometry::Point3D& center,
    units::Distance radius) const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    std::vector<std::shared_ptr<ISensor>> out;
    const double r_val = radius.value();
    if (!std::isfinite(r_val) || r_val < 0.0) {
        return out;
    }
    const double r_sq = r_val * r_val;
    for (const auto& [sid, ptr] : sensors_) {
        (void)sid;
        const geometry::Point3D p = ptr->descriptor().location.position;
        const double dx = p.x - center.x;
        const double dy = p.y - center.y;
        const double dz = p.z - center.z;
        if ((dx * dx + dy * dy + dz * dz) <= r_sq) {
            out.push_back(ptr);
        }
    }
    return out;
}

std::vector<std::shared_ptr<ISensor>> UniversalSensorRegistry::find_in_box(
    const geometry::BoundingBox& box) const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    std::vector<std::shared_ptr<ISensor>> out;
    for (const auto& [sid, ptr] : sensors_) {
        (void)sid;
        if (box.contains(ptr->descriptor().location.position)) {
            out.push_back(ptr);
        }
    }
    return out;
}

std::vector<UniversalSensorDescriptor> UniversalSensorRegistry::list_descriptors() const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    std::vector<UniversalSensorDescriptor> out;
    out.reserve(sensors_.size());
    for (const auto& [sid, ptr] : sensors_) {
        (void)sid;
        out.push_back(ptr->descriptor());
    }
    return out;
}

SensorRegistryHealthSummary UniversalSensorRegistry::health_summary() const {
    std::shared_lock<std::shared_mutex> lock(rw_mutex_);
    SensorRegistryHealthSummary summary;
    summary.total = sensors_.size();
    for (const auto& [sid, ptr] : sensors_) {
        (void)sid;
        if (ptr->status() == SensorOperationalStatus::Active) {
            ++summary.active;
        }
        switch (ptr->health()) {
            case SensorHealth::Healthy: ++summary.healthy; break;
            case SensorHealth::Degraded: ++summary.degraded; break;
            case SensorHealth::Offline: ++summary.offline; break;
            case SensorHealth::Faulted: ++summary.faulted; break;
            case SensorHealth::Uncalibrated: ++summary.uncalibrated; break;
            case SensorHealth::Unknown:
            case SensorHealth::Tampered:
                break;
        }
    }
    return summary;
}

} // namespace firevision::sensors
