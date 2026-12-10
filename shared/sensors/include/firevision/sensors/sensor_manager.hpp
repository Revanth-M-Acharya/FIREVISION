#ifndef FIREVISION_SENSORS_SENSOR_MANAGER_HPP
#define FIREVISION_SENSORS_SENSOR_MANAGER_HPP

#include <filesystem>
#include <memory>
#include <mutex>

#include "firevision/core/status.hpp"
#include "firevision/sensors/sensor_configuration.hpp"
#include "firevision/sensors/sensor_event_publisher.hpp"
#include "firevision/sensors/sensor_factory.hpp"
#include "firevision/sensors/sensor_persistence.hpp"
#include "firevision/sensors/sensor_registry.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

// Single-owner orchestrator for universal sensor provisioning, lifecycle, intake, and persistence.
class UniversalSensorManager final {
public:
    UniversalSensorManager(SensorFrameworkConfig config,
                           const time::TimeProvider& time_provider,
                           ISensorEventPublisher* event_publisher = nullptr);

    UniversalSensorManager(const UniversalSensorManager&) = delete;
    UniversalSensorManager& operator=(const UniversalSensorManager&) = delete;
    UniversalSensorManager(UniversalSensorManager&&) = delete;
    UniversalSensorManager& operator=(UniversalSensorManager&&) = delete;
    ~UniversalSensorManager() = default;

    [[nodiscard]] core::Result<std::shared_ptr<ISensor>> provision_sensor(SensorCreationSpec spec);
    [[nodiscard]] core::Status remove_sensor(domain::ids::SensorId id);
    [[nodiscard]] core::Status transition_sensor(domain::ids::SensorId id,
                                                 SensorOperationalStatus target);
    [[nodiscard]] core::Status update_calibration(domain::ids::SensorId id,
                                                  const SensorCalibration& calibration);
    [[nodiscard]] core::Result<SensorSample> ingest_sample(SensorSample sample);
    [[nodiscard]] std::size_t evaluate_watchdogs();

    [[nodiscard]] core::Status save_snapshot(const std::filesystem::path& path) const;
    [[nodiscard]] core::Status restore_snapshot(const std::filesystem::path& path);

    [[nodiscard]] const UniversalSensorRegistry& registry() const noexcept { return registry_; }
    [[nodiscard]] SensorFactory& factory() noexcept { return factory_; }
    [[nodiscard]] const SensorFrameworkConfig& config() const noexcept { return config_; }

private:
    SensorFrameworkConfig config_;
    const time::TimeProvider& time_provider_;
    NullSensorEventPublisher fallback_publisher_{};
    ISensorEventPublisher* publisher_;
    SensorFactory factory_{};
    UniversalSensorRegistry registry_;
    mutable std::mutex op_mutex_;
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_MANAGER_HPP
