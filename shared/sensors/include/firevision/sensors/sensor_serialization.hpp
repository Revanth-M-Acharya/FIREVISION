#ifndef FIREVISION_SENSORS_SENSOR_SERIALIZATION_HPP
#define FIREVISION_SENSORS_SENSOR_SERIALIZATION_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/sensors/sensor_types.hpp"

namespace firevision::sensors {

inline constexpr std::uint32_t kUniversalSensorMagic = 0x46565553U; // "FVUS"
inline constexpr std::uint32_t kMaxCodecStringBytes = 256U;
inline constexpr std::uint32_t kMaxCodecTagCount = 64U;

class SensorBinaryCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_descriptor(
        const UniversalSensorDescriptor& d);
    [[nodiscard]] static core::Result<UniversalSensorDescriptor> deserialize_descriptor(
        const std::vector<std::uint8_t>& bytes);

    [[nodiscard]] static std::vector<std::uint8_t> serialize_sample(const SensorSample& sample);
    [[nodiscard]] static core::Result<SensorSample> deserialize_sample(
        const std::vector<std::uint8_t>& bytes);

    [[nodiscard]] static std::vector<std::uint8_t> serialize_registry_snapshot(
        const std::vector<UniversalSensorDescriptor>& descriptors);
    [[nodiscard]] static core::Result<std::vector<UniversalSensorDescriptor>>
    deserialize_registry_snapshot(const std::vector<std::uint8_t>& bytes);
};

class SensorJsonCodec final {
public:
    [[nodiscard]] static std::string serialize_descriptor_json(
        const UniversalSensorDescriptor& d);
    [[nodiscard]] static std::string serialize_registry_json(
        const std::vector<UniversalSensorDescriptor>& descriptors);
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_SERIALIZATION_HPP
