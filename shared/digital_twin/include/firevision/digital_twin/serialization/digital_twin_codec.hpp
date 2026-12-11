#ifndef FIREVISION_DIGITAL_TWIN_SERIALIZATION_DIGITAL_TWIN_CODEC_HPP
#define FIREVISION_DIGITAL_TWIN_SERIALIZATION_DIGITAL_TWIN_CODEC_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/rendering/render_snapshot.hpp"

namespace firevision::digital_twin {

// Binary "FVDT" (0x46564454U) FNV-1a checksummed codec + JSON exporter for RenderSnapshot.
class DigitalTwinBinaryCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_snapshot(
        const RenderSnapshot& snapshot);
    [[nodiscard]] static core::Result<RenderSnapshot> deserialize_snapshot(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const RenderSnapshot& snapshot);
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_SERIALIZATION_DIGITAL_TWIN_CODEC_HPP
