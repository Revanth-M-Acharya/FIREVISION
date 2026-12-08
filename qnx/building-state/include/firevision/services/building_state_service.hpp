#ifndef FIREVISION_QNX_BUILDING_STATE_SERVICE_HPP
#define FIREVISION_QNX_BUILDING_STATE_SERVICE_HPP

#include <cstdint>

#include "firevision/ipc/service_runner.hpp"

namespace firevision::services {

// Empty Phase 1 infrastructure state container (no fire/smoke/hazard logic).
struct BuildingStateModel {
    std::uint64_t version{0U};
    bool initialized{false};
};

class BuildingStateService final : public ipc::ManagedService {
public:
    BuildingStateService();

    [[nodiscard]] const BuildingStateModel& state() const noexcept;

protected:
    [[nodiscard]] core::Status on_configure(const config::ConfigStore& store) override;
    void on_shutdown() noexcept override;

private:
    BuildingStateModel state_{};
};

} // namespace firevision::services

#endif // FIREVISION_QNX_BUILDING_STATE_SERVICE_HPP
