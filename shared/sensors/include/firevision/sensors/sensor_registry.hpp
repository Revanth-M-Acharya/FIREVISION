#ifndef FIREVISION_SENSORS_SENSOR_REGISTRY_HPP
#define FIREVISION_SENSORS_SENSOR_REGISTRY_HPP

#include <cstddef>
#include <map>
#include <memory>
#include <shared_mutex>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/sensors/sensor_interface.hpp"
#include "firevision/sensors/sensor_types.hpp"
#include "firevision/units/units.hpp"

namespace firevision::sensors {

struct SensorRegistryHealthSummary {
    std::size_t total{0U};
    std::size_t active{0U};
    std::size_t healthy{0U};
    std::size_t degraded{0U};
    std::size_t offline{0U};
    std::size_t faulted{0U};
    std::size_t uncalibrated{0U};
};

// Thread-safe single-owner universal sensor registry supporting multi-reader queries.
class UniversalSensorRegistry final {
public:
    explicit UniversalSensorRegistry(std::size_t max_capacity = kMaxUniversalSensors);

    UniversalSensorRegistry(const UniversalSensorRegistry&) = delete;
    UniversalSensorRegistry& operator=(const UniversalSensorRegistry&) = delete;
    UniversalSensorRegistry(UniversalSensorRegistry&&) = delete;
    UniversalSensorRegistry& operator=(UniversalSensorRegistry&&) = delete;
    ~UniversalSensorRegistry() = default;

    [[nodiscard]] core::Status register_sensor(std::shared_ptr<ISensor> sensor);
    [[nodiscard]] core::Status unregister_sensor(domain::ids::SensorId id);
    void clear();

    [[nodiscard]] bool contains(domain::ids::SensorId id) const;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] core::Result<std::shared_ptr<ISensor>> find_by_id(
        domain::ids::SensorId id) const;

    [[nodiscard]] std::vector<std::shared_ptr<ISensor>> find_by_type(
        UniversalSensorType type) const;
    [[nodiscard]] std::vector<std::shared_ptr<ISensor>> find_by_building(
        domain::ids::BuildingId building_id) const;
    [[nodiscard]] std::vector<std::shared_ptr<ISensor>> find_by_floor(
        domain::ids::FloorId floor_id) const;
    [[nodiscard]] std::vector<std::shared_ptr<ISensor>> find_by_zone(
        domain::ids::ZoneId zone_id) const;
    [[nodiscard]] std::vector<std::shared_ptr<ISensor>> find_by_room(
        domain::ids::RoomId room_id) const;
    [[nodiscard]] std::vector<std::shared_ptr<ISensor>> find_by_health(
        SensorHealth health) const;
    [[nodiscard]] std::vector<std::shared_ptr<ISensor>> find_by_status(
        SensorOperationalStatus status) const;
    [[nodiscard]] std::vector<std::shared_ptr<ISensor>> find_within_radius(
        const geometry::Point3D& center,
        units::Distance radius) const;
    [[nodiscard]] std::vector<std::shared_ptr<ISensor>> find_in_box(
        const geometry::BoundingBox& box) const;

    [[nodiscard]] std::vector<UniversalSensorDescriptor> list_descriptors() const;
    [[nodiscard]] SensorRegistryHealthSummary health_summary() const;

private:
    std::size_t max_capacity_;
    mutable std::shared_mutex rw_mutex_;
    std::map<domain::ids::SensorId, std::shared_ptr<ISensor>> sensors_{};
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_REGISTRY_HPP
