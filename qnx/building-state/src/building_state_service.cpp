#include "firevision/services/building_state_service.hpp"

namespace firevision::services {

BuildingStateService::BuildingStateService()
    : ipc::ManagedService("BuildingStateService", "building_state") {}

const BuildingStateModel& BuildingStateService::state() const noexcept {
    return state_;
}

core::Status BuildingStateService::load_static_model(
    const building_state::StaticBuildingModel& model,
    time::Duration freshness_limit) {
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

    auto next_mgr = std::make_unique<building_state::WorldStateManager>(
        res.value(), freshness_limit, time_provider_);

    state_.static_model = res.value();
    state_.has_static_model = true;
    world_manager_ = std::move(next_mgr);
    ++state_.version;
    logger().log(logger::LogLevel::Info, "StaticModelLoaded",
                 "BuildingId=" + std::to_string(model.identity.id.value()) +
                     " version=" + std::to_string(state_.version));
    return core::Status::success();
}

building_state::WorldStateManager* BuildingStateService::world_manager() noexcept {
    return world_manager_.get();
}

const building_state::WorldStateManager* BuildingStateService::world_manager() const noexcept {
    return world_manager_.get();
}

core::Result<building_state::WorldStateSnapshot> BuildingStateService::current_snapshot() const {
    if (!state_.initialized || world_manager_ == nullptr) {
        return core::Status::failure(core::ErrorCode::NotInitialized,
                                     "WorldStateManager not initialized");
    }
    return world_manager_->snapshot();
}

core::Status BuildingStateService::save_checkpoint(const std::string& file_path) {
    if (!state_.initialized || !state_.has_static_model || world_manager_ == nullptr) {
        return core::Status::failure(core::ErrorCode::NotInitialized,
                                     "Cannot save checkpoint without active WorldStateManager");
    }
    building_state::BsmCheckpoint cp;
    cp.static_model = world_manager_->static_digital_model();
    cp.world_snapshot = world_manager_->snapshot();

    const building_state::BsmCheckpointFileStore store;
    const core::Status st = store.save(file_path, cp);
    if (!st.ok()) {
        logger().error("CheckpointSaveFailed", st.message);
    }
    return st;
}

core::Status BuildingStateService::restore_checkpoint(const std::string& file_path,
                                                      time::Duration freshness_limit) {
    if (!state_.initialized) {
        return core::Status::failure(core::ErrorCode::NotInitialized,
                                     "BuildingStateService not initialized");
    }
    const building_state::BsmCheckpointFileStore store;
    const auto cp_res = store.load(file_path);
    if (!cp_res.ok()) {
        logger().error("CheckpointLoadFailed", cp_res.status().message);
        return cp_res.status();
    }

    auto next_mgr = std::make_unique<building_state::WorldStateManager>(
        cp_res.value().static_model, freshness_limit, time_provider_);
    const core::Status rest_st = next_mgr->restore_from_snapshot(cp_res.value().world_snapshot);
    if (!rest_st.ok()) {
        logger().error("CheckpointRestoreFailed", rest_st.message);
        return rest_st;
    }

    state_.static_model = cp_res.value().static_model;
    state_.has_static_model = true;
    state_.version = cp_res.value().world_snapshot.bsm_version;
    world_manager_ = std::move(next_mgr);
    logger().log(logger::LogLevel::Info, "CheckpointRestored",
                 "bsm_version=" + std::to_string(state_.version));
    return core::Status::success();
}

core::Status BuildingStateService::on_configure(const config::ConfigStore& /*store*/) {
    state_.version = 0U;
    state_.initialized = true;
    state_.has_static_model = false;
    state_.static_model.reset();
    world_manager_.reset();
    return core::Status::success();
}

void BuildingStateService::on_shutdown() noexcept {
    state_.initialized = false;
    state_.has_static_model = false;
    state_.static_model.reset();
    world_manager_.reset();
}

} // namespace firevision::services
