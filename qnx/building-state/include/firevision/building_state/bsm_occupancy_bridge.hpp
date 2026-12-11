#ifndef FIREVISION_BUILDING_STATE_BSM_OCCUPANCY_BRIDGE_HPP
#define FIREVISION_BUILDING_STATE_BSM_OCCUPANCY_BRIDGE_HPP

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>

#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/status.hpp"
#include "firevision/sensors/occupancy_intelligence_engine.hpp"
#include "firevision/sensors/occupancy_types.hpp"

namespace firevision::building_state {

class BsmOccupancyBridge final : public sensors::IOccupancyIntelligenceSink {
public:
    explicit BsmOccupancyBridge(WorldStateManager& world_manager,
                                std::string bridge_id = "bsm-occupancy-bridge");

    BsmOccupancyBridge(const BsmOccupancyBridge&) = delete;
    BsmOccupancyBridge& operator=(const BsmOccupancyBridge&) = delete;

    std::size_t seed_exits(sensors::OccupancyIntelligenceEngine& engine) const;

    [[nodiscard]] std::string sink_name() const override { return bridge_id_; }
    [[nodiscard]] core::Status on_occupancy_updated(
        const sensors::OccupancyIntelligenceSnapshot& snapshot) override;

    [[nodiscard]] std::uint64_t occupants_synced() const noexcept;
    [[nodiscard]] std::uint64_t firefighters_synced() const noexcept;
    [[nodiscard]] std::uint64_t skipped_count() const noexcept;
    [[nodiscard]] std::uint64_t failed_count() const noexcept;

private:
    WorldStateManager& world_manager_;
    std::string bridge_id_;
    mutable std::mutex mutex_{};
    std::map<std::uint64_t, time::Timestamp> last_track_ts_{};
    std::uint64_t next_env_seq_{1U};
    std::atomic<std::uint64_t> occupants_synced_{0U};
    std::atomic<std::uint64_t> firefighters_synced_{0U};
    std::atomic<std::uint64_t> skipped_count_{0U};
    std::atomic<std::uint64_t> failed_count_{0U};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BSM_OCCUPANCY_BRIDGE_HPP
