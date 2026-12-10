#ifndef FIREVISION_SENSORS_SENSOR_CONFIGURATION_HPP
#define FIREVISION_SENSORS_SENSOR_CONFIGURATION_HPP

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <string>

#include "firevision/config/config.hpp"
#include "firevision/core/status.hpp"
#include "firevision/sensors/sensor_types.hpp"

namespace firevision::sensors {

struct SensorFrameworkConfig {
    std::size_t max_sensors{kMaxUniversalSensors};
    std::size_t sample_history_capacity{kDefaultSampleHistoryCapacity};
    std::chrono::milliseconds default_max_reading_age{std::chrono::milliseconds(5000)};
    std::chrono::milliseconds default_calibration_ttl{std::chrono::hours(24 * 365)};
    bool publish_events{true};
    bool auto_activate_on_register{false};
    SensorOwner default_owner{"UniversalSensorManager", "default", "safety-ops", 0U};
};

class SensorConfigLoader final {
public:
    [[nodiscard]] static core::Result<SensorFrameworkConfig> from_config_store(
        const config::ConfigStore& store);

    [[nodiscard]] static core::Result<SensorFrameworkConfig> load_file(
        const std::filesystem::path& path);

    [[nodiscard]] static core::Status validate(const SensorFrameworkConfig& cfg);
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_CONFIGURATION_HPP
