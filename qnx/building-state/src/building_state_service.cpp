#include "firevision/services/building_state_service.hpp"

namespace firevision::services {

BuildingStateService::BuildingStateService()
    : ipc::ManagedService("BuildingStateService", "building_state") {}

const BuildingStateModel& BuildingStateService::state() const noexcept {
    return state_;
}

core::Status BuildingStateService::load_static_model(
    const building_state::StaticBuildingModel& model) {
    if (!state_.initialized) {
        return core::Status::failure(core::ErrorCode::NotInitialized,
                                     "BuildingStateService not initialized");
    }
    const auto res = building_state::StaticBuildingDigitalModelFactory::create(
        model, validation::ValidationContext{"BuildingStateService", "StaticBuildingDigitalModel"});
    if (!res.ok()) {
        logger().error("StaticModelLoadFailed", res.status().message);
        return res.status();
    }
    state_.static_model = res.value();
    state_.has_static_model = true;
    ++state_.version;
    logger().log(logger::LogLevel::Info, "StaticModelLoaded",
                 "BuildingId=" + std::to_string(model.identity.id.value()) +
                     " version=" + std::to_string(state_.version));
    return core::Status::success();
}

core::Status BuildingStateService::on_configure(const config::ConfigStore& /*store*/) {
    state_.version = 0U;
    state_.initialized = true;
    state_.has_static_model = false;
    state_.static_model.reset();
    return core::Status::success();
}

void BuildingStateService::on_shutdown() noexcept {
    state_.initialized = false;
    state_.has_static_model = false;
    state_.static_model.reset();
}

} // namespace firevision::services
