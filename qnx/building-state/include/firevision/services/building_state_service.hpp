#ifndef FIREVISION_QNX_BUILDING_STATE_SERVICE_HPP
#define FIREVISION_QNX_BUILDING_STATE_SERVICE_HPP

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

#include "firevision/building_state/bsm_persistence.hpp"
#include "firevision/building_state/building_queries.hpp"
#include "firevision/building_state/static_building_digital_model.hpp"
#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/ipc/service_runner.hpp"
#include "firevision/time/time.hpp"

namespace firevision::services {

inline constexpr std::int64_t kDefaultFreshnessSeconds = 30;

// Building State container (starts empty at version 0; hosts active WorldStateManager once loaded).
struct BuildingStateModel {
    std::uint64_t version{0U};
    bool initialized{false};
    bool has_static_model{false};
    std::optional<building_state::StaticBuildingDigitalModel> static_model{};
};

class BuildingStateService final : public ipc::ManagedService {
public:
    BuildingStateService();

    BuildingStateService(const BuildingStateService&) = delete;
    BuildingStateService& operator=(const BuildingStateService&) = delete;

    [[nodiscard]] const BuildingStateModel& state() const noexcept;
    [[nodiscard]] BuildingStateModel state_snapshot() const;
    [[nodiscard]] core::Status load_static_model(
        const building_state::StaticBuildingModel& model,
        time::Duration freshness_limit = time::Duration::from_seconds(kDefaultFreshnessSeconds));

    [[nodiscard]] building_state::WorldStateManager* world_manager() noexcept;
    [[nodiscard]] const building_state::WorldStateManager* world_manager() const noexcept;

    [[nodiscard]] core::Result<building_state::WorldStateSnapshot> current_snapshot() const;
    [[nodiscard]] core::Status save_checkpoint(const std::string& file_path);
    [[nodiscard]] core::Status restore_checkpoint(
        const std::string& file_path,
        time::Duration freshness_limit = time::Duration::from_seconds(kDefaultFreshnessSeconds));

protected:
    [[nodiscard]] core::Status on_configure(const config::ConfigStore& store) override;
    void on_shutdown() noexcept override;

private:
    mutable std::mutex service_mutex_{};
    BuildingStateModel state_{};
    time::DefaultTimeProvider time_provider_{};
    std::unique_ptr<building_state::WorldStateManager> world_manager_{};
};

} // namespace firevision::services

#endif // FIREVISION_QNX_BUILDING_STATE_SERVICE_HPP
