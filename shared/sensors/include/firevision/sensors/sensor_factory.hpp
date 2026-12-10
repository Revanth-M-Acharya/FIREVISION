#ifndef FIREVISION_SENSORS_SENSOR_FACTORY_HPP
#define FIREVISION_SENSORS_SENSOR_FACTORY_HPP

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "firevision/core/status.hpp"
#include "firevision/sensors/sensor_interface.hpp"
#include "firevision/sensors/sensor_types.hpp"

namespace firevision::sensors {

struct SensorCreationSpec {
    domain::ids::SensorId id{};
    UniversalSensorType type{UniversalSensorType::Unspecified};
    SensorMetadata metadata{};
    SensorLocation location{};
    SensorBuildingMapping building_mapping{};
    SensorCalibration calibration{};
    SensorOperationalStatus initial_status{SensorOperationalStatus::Provisioned};
    SensorHealth initial_health{SensorHealth::Healthy};
    double initial_confidence{1.0};
    std::chrono::milliseconds max_reading_age{std::chrono::milliseconds(0)};
    SensorOwner owner{};
    bool use_default_calibration_if_unconfigured{true};
};

class SensorFactory final {
public:
    using CreatorFn = std::function<core::Result<std::shared_ptr<ISensor>>(
        const UniversalSensorDescriptor&)>;

    SensorFactory() = default;
    SensorFactory(const SensorFactory&) = delete;
    SensorFactory& operator=(const SensorFactory&) = delete;

    [[nodiscard]] core::Result<UniversalSensorDescriptor> build_descriptor(
        const SensorCreationSpec& spec,
        const time::Timestamp& now) const;

    [[nodiscard]] core::Result<std::shared_ptr<ISensor>> create(
        const SensorCreationSpec& spec,
        const time::Timestamp& now) const;

    core::Status register_custom_creator(UniversalSensorType type, CreatorFn creator);
    [[nodiscard]] bool has_custom_creator(UniversalSensorType type) const;

private:
    mutable std::mutex mutex_;
    std::map<UniversalSensorType, CreatorFn> custom_creators_{};
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_FACTORY_HPP
