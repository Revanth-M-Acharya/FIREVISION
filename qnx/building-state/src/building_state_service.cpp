#include "firevision/services/building_state_service.hpp"

namespace firevision::services {

BuildingStateService::BuildingStateService()
    : ipc::ManagedService("BuildingStateService", "building_state") {}

const BuildingStateModel& BuildingStateService::state() const noexcept {
    return state_;
}

core::Status BuildingStateService::on_configure(const config::ConfigStore& /*store*/) {
    state_.version = 0U;
    state_.initialized = true;
    return core::Status::success();
}

void BuildingStateService::on_shutdown() noexcept {
    state_.initialized = false;
}

} // namespace firevision::services
