#ifndef FIREVISION_BUILDING_STATE_BSM_DIGITAL_TWIN_BRIDGE_HPP
#define FIREVISION_BUILDING_STATE_BSM_DIGITAL_TWIN_BRIDGE_HPP

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>

#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/status.hpp"
#include "firevision/digital_twin/rendering/building_renderer.hpp"
#include "firevision/digital_twin/rendering/floor_renderer.hpp"

namespace firevision::building_state {

// Single-owner synchronization bridge keeping BuildingRenderer locked to WorldStateManager.
class BsmDigitalTwinBridge final {
public:
    BsmDigitalTwinBridge(const WorldStateManager& world_manager,
                         digital_twin::BuildingRenderer& renderer,
                         std::string bridge_id = "bsm-digital-twin-bridge");

    BsmDigitalTwinBridge(const BsmDigitalTwinBridge&) = delete;
    BsmDigitalTwinBridge& operator=(const BsmDigitalTwinBridge&) = delete;

    [[nodiscard]] core::Status sync_now();
    [[nodiscard]] core::Status sync_floor_renderer(
        digital_twin::FloorRenderer& floor_renderer) const;

    [[nodiscard]] std::uint64_t last_synced_bsm_version() const noexcept;
    [[nodiscard]] std::uint64_t last_synced_map_revision() const noexcept;
    [[nodiscard]] std::uint64_t sync_count() const noexcept;
    [[nodiscard]] std::uint64_t full_rebuilds() const noexcept;
    [[nodiscard]] std::uint64_t resync_gaps() const noexcept;

private:
    static digital_twin::BuildingGeometryInput build_geometry_input(
        const WorldStateSnapshot& ws);

    const WorldStateManager& world_manager_;
    digital_twin::BuildingRenderer& renderer_;
    std::string bridge_id_;

    mutable std::mutex mutex_{};
    bool has_synced_{false};
    std::uint64_t last_bsm_version_{0U};
    std::uint64_t last_map_revision_{0U};
    std::atomic<std::uint64_t> sync_count_{0U};
    std::atomic<std::uint64_t> full_rebuilds_{0U};
    std::atomic<std::uint64_t> resync_gaps_{0U};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BSM_DIGITAL_TWIN_BRIDGE_HPP
