#ifndef FIREVISION_BUILDING_STATE_BSM_FUSION_SINK_HPP
#define FIREVISION_BUILDING_STATE_BSM_FUSION_SINK_HPP

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>

#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/status.hpp"
#include "firevision/sensors/sensor_fusion_types.hpp"

namespace firevision::building_state {

class BsmFusionSink final : public sensors::IFusionOutputSink {
public:
    explicit BsmFusionSink(WorldStateManager& world_manager,
                           std::string sink_id = "bsm-fusion-sink",
                           double hazard_publish_threshold = 0.55);

    BsmFusionSink(const BsmFusionSink&) = delete;
    BsmFusionSink& operator=(const BsmFusionSink&) = delete;

    [[nodiscard]] std::string sink_name() const override { return sink_id_; }
    [[nodiscard]] core::Status on_fusion_updated(
        const sensors::FusionZoneSummary& summary) override;

    [[nodiscard]] std::uint64_t applied_count() const noexcept;
    [[nodiscard]] std::uint64_t skipped_count() const noexcept;
    [[nodiscard]] std::uint64_t failed_count() const noexcept;

private:
    WorldStateManager& world_manager_;
    std::string sink_id_;
    double hazard_publish_threshold_;
    mutable std::mutex mutex_{};
    std::map<domain::ids::ZoneId, time::Timestamp> last_zone_ts_{};
    std::uint64_t next_env_seq_{1U};
    std::atomic<std::uint64_t> applied_count_{0U};
    std::atomic<std::uint64_t> skipped_count_{0U};
    std::atomic<std::uint64_t> failed_count_{0U};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BSM_FUSION_SINK_HPP
