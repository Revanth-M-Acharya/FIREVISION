#ifndef FIREVISION_QNX_IPC_SERVICE_HPP
#define FIREVISION_QNX_IPC_SERVICE_HPP

#include <cstdint>
#include <map>
#include <string>

#include "firevision/ipc/service_runner.hpp"

namespace firevision::services {

struct RegisteredEndpoint {
    std::string service_name{};
    std::string attach_path{};
    std::uint64_t registered_at_ms{0U};
};

// Native QNX IPC infrastructure service: endpoint registration & Ping/Status/Heartbeat.
// Contains no operational business logic.
class IPCService final : public ipc::ManagedService {
public:
    IPCService();

    [[nodiscard]] core::Status register_endpoint(const std::string& service_name,
                                                 const std::string& attach_path);
    [[nodiscard]] core::Result<RegisteredEndpoint> lookup_endpoint(
        const std::string& service_name) const;
    [[nodiscard]] std::size_t endpoint_count() const noexcept;

protected:
    [[nodiscard]] core::Status on_configure(const config::ConfigStore& store) override;
    void on_shutdown() noexcept override;

private:
    std::map<std::string, RegisteredEndpoint> registry_;
};

} // namespace firevision::services

#endif // FIREVISION_QNX_IPC_SERVICE_HPP
