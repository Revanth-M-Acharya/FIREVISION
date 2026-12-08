#include "firevision/services/configuration_service.hpp"

namespace firevision::services {

ConfigurationService::ConfigurationService()
    : ipc::ManagedService("ConfigurationService", "configuration") {}

core::Status ConfigurationService::on_configure(const config::ConfigStore& store) {
    const core::Status valid =
        config::ConfigLoader::validate(store, config::ConfigSchema::default_service_schema());
    if (!valid.ok()) {
        validated_ = false;
        return valid;
    }
    validated_ = true;
    return core::Status::success();
}

void ConfigurationService::on_shutdown() noexcept {
    validated_ = false;
}

core::Result<std::string> ConfigurationService::get_setting(const std::string& key) const {
    if (!validated_) {
        return core::Status::failure(core::ErrorCode::NotInitialized,
                                     "ConfigurationService not validated");
    }
    return config().get_string(key);
}

bool ConfigurationService::is_validated() const noexcept {
    return validated_;
}

} // namespace firevision::services
