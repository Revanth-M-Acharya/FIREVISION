#ifndef FIREVISION_IPC_SERVICE_RUNNER_HPP
#define FIREVISION_IPC_SERVICE_RUNNER_HPP

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "firevision/config/config.hpp"
#include "firevision/core/service_base.hpp"
#include "firevision/core/status.hpp"
#include "firevision/ipc/ipc_channel.hpp"
#include "firevision/ipc/service_endpoint.hpp"
#include "firevision/logger/logger.hpp"

namespace firevision::ipc {

inline constexpr std::uint32_t kDefaultPollTimeoutMs = 250U;

// Base runtime helper shared by all Phase 1 QNX services to enforce consistent
// startup, config validation, structured logging, IPC attachment, heartbeat, and shutdown.
class ManagedService {
public:
    ManagedService(std::string service_name, std::string attach_suffix);
    virtual ~ManagedService() = default;

    ManagedService(const ManagedService&) = delete;
    ManagedService& operator=(const ManagedService&) = delete;

    [[nodiscard]] core::Status start(std::unique_ptr<IIpcServer> ipc_server);
    [[nodiscard]] core::Status start(const std::string& config_path,
                                     std::unique_ptr<IIpcServer> ipc_server);
    [[nodiscard]] core::Status step(std::uint32_t poll_timeout_ms = kDefaultPollTimeoutMs);
    void stop() noexcept;

    [[nodiscard]] const core::ServiceLifecycle& lifecycle() const noexcept;
    [[nodiscard]] logger::Logger& logger() noexcept;
    [[nodiscard]] const config::ConfigStore& config() const noexcept;
    [[nodiscard]] ServiceMessageDispatcher& dispatcher() noexcept;

protected:
    [[nodiscard]] virtual core::Status on_configure(const config::ConfigStore& store);
    virtual void on_tick();
    virtual void on_shutdown() noexcept;

private:
    core::ServiceLifecycle lifecycle_;
    std::string attach_suffix_;
    logger::Logger logger_;
    config::ConfigStore config_;
    ServiceMessageDispatcher dispatcher_;
    std::unique_ptr<IIpcServer> ipc_server_{};
    std::uint32_t heartbeat_interval_ms_{core::kDefaultHeartbeatIntervalMs};
    std::uint64_t last_heartbeat_uptime_ms_{0U};
};

// Standard POSIX signal-aware entry loop for native QNX service executables.
[[nodiscard]] int run_native_service_main(ManagedService& service, int argc, char* argv[]);

} // namespace firevision::ipc

#endif // FIREVISION_IPC_SERVICE_RUNNER_HPP
