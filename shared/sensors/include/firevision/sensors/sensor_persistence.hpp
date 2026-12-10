#ifndef FIREVISION_SENSORS_SENSOR_PERSISTENCE_HPP
#define FIREVISION_SENSORS_SENSOR_PERSISTENCE_HPP

#include <cstddef>
#include <filesystem>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/sensors/sensor_types.hpp"

namespace firevision::sensors {

inline constexpr std::size_t kDefaultMaxSensorSnapshotBytes = 32U * 1024U * 1024U;

class SensorRegistryFileStore final {
public:
    explicit SensorRegistryFileStore(std::size_t max_bytes = kDefaultMaxSensorSnapshotBytes);

    [[nodiscard]] core::Status save(
        const std::filesystem::path& file_path,
        const std::vector<UniversalSensorDescriptor>& descriptors) const;

    [[nodiscard]] core::Result<std::vector<UniversalSensorDescriptor>> load(
        const std::filesystem::path& file_path) const;

private:
    std::size_t max_bytes_;
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_PERSISTENCE_HPP
