#include "firevision/services/ipc_service.hpp"

namespace firevision::services {

IPCService::IPCService() : ipc::ManagedService("IPCService", "ipc") {}

core::Status IPCService::on_configure(const config::ConfigStore& store) {
    registry_.clear();
    const auto ns_res = store.get_string("ipc_namespace");
    if (!ns_res.ok()) {
        return ns_res.status();
    }
    return register_endpoint("IPCService", ns_res.value() + "/ipc");
}

void IPCService::on_shutdown() noexcept {
    registry_.clear();
}

core::Status IPCService::register_endpoint(const std::string& service_name,
                                           const std::string& attach_path) {
    if (service_name.empty() || attach_path.empty()) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Service name and attach path must be non-empty");
    }
    RegisteredEndpoint ep;
    ep.service_name = service_name;
    ep.attach_path = attach_path;
    ep.registered_at_ms = core::current_unix_ms();
    registry_[service_name] = std::move(ep);
    return core::Status::success();
}

core::Result<RegisteredEndpoint> IPCService::lookup_endpoint(
    const std::string& service_name) const {
    const auto it = registry_.find(service_name);
    if (it == registry_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "Unregistered endpoint: " + service_name);
    }
    return it->second;
}

std::size_t IPCService::endpoint_count() const noexcept {
    return registry_.size();
}

} // namespace firevision::services
