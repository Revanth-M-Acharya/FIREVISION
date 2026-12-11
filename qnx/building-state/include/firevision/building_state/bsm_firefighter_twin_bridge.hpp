#ifndef FIREVISION_BUILDING_STATE_BSM_FIREFIGHTER_TWIN_BRIDGE_HPP
#define FIREVISION_BUILDING_STATE_BSM_FIREFIGHTER_TWIN_BRIDGE_HPP

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>

#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/status.hpp"
#include "firevision/sensors/firefighter_twin_engine.hpp"
#include "firevision/sensors/firefighter_twin_types.hpp"

namespace firevision::building_state {

class BsmFirefighterTwinBridge final : public sensors::IFirefighterTwinSink {
public:
    explicit BsmFirefighterTwinBridge(WorldStateManager& world_manager,
                                      std::string bridge_id = "bsm-ff-twin-bridge");

    BsmFirefighterTwinBridge(const BsmFirefighterTwinBridge&) = delete;
    BsmFirefighterTwinBridge& operator=(const BsmFirefighterTwinBridge&) = delete;

    std::size_t seed_exits(sensors::FirefighterDigitalTwinEngine& engine) const;

    [[nodiscard]] std::string sink_name() const override { return bridge_id_; }
    [[nodiscard]] core::Status on_firefighter_twin_updated(
        const sensors::SquadDigitalTwinSnapshot& snapshot) override;

    [[nodiscard]] std::uint64_t synced_count() const noexcept;
    [[nodiscard]] std::uint64_t skipped_count() const noexcept;
    [[nodiscard]] std::uint64_t failed_count() const noexcept;

private:
    WorldStateManager& world_manager_;
    std::string bridge_id_;
    mutable std::mutex mutex_{};
    std::map<domain::ids::FirefighterId, time::Timestamp> last_sync_ts_{};
    std::uint64_t next_seq_{1U};
    std::atomic<std::uint64_t> synced_count_{0U};
    std::atomic<std::uint64_t> skipped_count_{0U};
    std::atomic<std::uint64_t> failed_count_{0U};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BSM_FIREFIGHTER_TWIN_BRIDGE_HPP
