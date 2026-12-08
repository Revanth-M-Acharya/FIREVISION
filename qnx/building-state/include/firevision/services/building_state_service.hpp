#ifndef FIREVISION_QNX_BUILDING_STATE_SERVICE_HPP
#define FIREVISION_QNX_BUILDING_STATE_SERVICE_HPP

#include <cstdint>
#include <optional>

#include "firevision/building_state/static_building_digital_model.hpp"
#include "firevision/ipc/service_runner.hpp"

namespace firevision::services {

// Building State container (starts empty at version 0; holds optional validated static model).
struct BuildingStateModel {
    std::uint64_t version{0U};
    bool initialized{false};
    bool has_static_model{false};
    std::optional<building_state::StaticBuildingDigitalModel> static_model{};
};

class BuildingStateService final : public ipc::ManagedService {
public:
    BuildingStateService();

    [[nodiscard]] const BuildingStateModel& state() const noexcept;
    [[nodiscard]] core::Status load_static_model(
        const building_state::StaticBuildingModel& model);

protected:
    [[nodiscard]] core::Status on_configure(const config::ConfigStore& store) override;
    void on_shutdown() noexcept override;

private:
    BuildingStateModel state_{};
};

} // namespace firevision::services

#endif // FIREVISION_QNX_BUILDING_STATE_SERVICE_HPP
