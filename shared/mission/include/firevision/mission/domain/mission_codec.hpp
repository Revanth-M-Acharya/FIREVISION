#ifndef FIREVISION_MISSION_DOMAIN_MISSION_CODEC_HPP
#define FIREVISION_MISSION_DOMAIN_MISSION_CODEC_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/mission/domain/mission_domain_types.hpp"

namespace firevision::mission {

struct MissionValidationReport {
    bool valid{false};
    std::vector<std::string> errors{};
    std::vector<std::string> warnings{};

    MissionValidationReport() = default;
    ~MissionValidationReport() = default;
    MissionValidationReport(const MissionValidationReport& other);
    MissionValidationReport& operator=(const MissionValidationReport& other);
    MissionValidationReport(MissionValidationReport&&) noexcept = default;
    MissionValidationReport& operator=(MissionValidationReport&&) noexcept = default;
};

class MissionValidator final {
public:
    [[nodiscard]] static MissionValidationReport validate_graph(const MissionGraph& graph);
    [[nodiscard]] static MissionValidationReport validate_decision(
        const MissionDecision& decision);
    [[nodiscard]] static MissionValidationReport validate_mission(
        const MissionState& mission);
    [[nodiscard]] static MissionValidationReport validate_recommendation(
        const MissionRecommendation& rec);
    [[nodiscard]] static MissionValidationReport validate_snapshot(
        const MissionSnapshot& snapshot);
};

// Deterministic binary ("FVMN") & JSON codec for immutable MissionSnapshot persistence & replay.
class MissionCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_binary(
        const MissionSnapshot& snapshot);
    [[nodiscard]] static core::Result<MissionSnapshot> deserialize_binary(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const MissionSnapshot& snapshot);
    [[nodiscard]] static core::Status save_binary_file(
        const MissionSnapshot& snapshot,
        const std::string& file_path);
    [[nodiscard]] static core::Result<MissionSnapshot> load_binary_file(
        const std::string& file_path);
};

} // namespace firevision::mission

#endif // FIREVISION_MISSION_DOMAIN_MISSION_CODEC_HPP
