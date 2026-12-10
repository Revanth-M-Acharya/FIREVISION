#ifndef FIREVISION_CORE_SERVICE_BASE_HPP
#define FIREVISION_CORE_SERVICE_BASE_HPP

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>

#include "firevision/core/status.hpp"

namespace firevision::core {

inline constexpr std::uint32_t kDefaultHeartbeatIntervalMs = 1000U;
inline constexpr const char* kServiceVersion = "0.1.0";

// Base lifecycle controller for FireVision native services.
// Manages startup, running state, uptime calculation, PID, and graceful shutdown.
class ServiceLifecycle {
public:
    explicit ServiceLifecycle(std::string service_name, std::string version = kServiceVersion);
    ~ServiceLifecycle() = default;

    ServiceLifecycle(const ServiceLifecycle&) = delete;
    ServiceLifecycle& operator=(const ServiceLifecycle&) = delete;
    ServiceLifecycle(ServiceLifecycle&&) = delete;
    ServiceLifecycle& operator=(ServiceLifecycle&&) = delete;

    void mark_starting() noexcept;
    void mark_healthy() noexcept;
    void mark_degraded() noexcept;
    void mark_failed() noexcept;
    void request_shutdown() noexcept;
    void mark_stopped() noexcept;

    [[nodiscard]] bool is_running() const noexcept;
    [[nodiscard]] bool shutdown_requested() const noexcept;
    [[nodiscard]] HealthState health() const noexcept;
    [[nodiscard]] std::uint64_t uptime_ms() const noexcept;
    [[nodiscard]] std::int64_t pid() const noexcept;
    [[nodiscard]] const std::string& name() const noexcept;
    [[nodiscard]] const std::string& version() const noexcept;
    [[nodiscard]] ServiceInfo snapshot() const;

private:
    std::string name_;
    std::string version_;
    std::int64_t pid_{0};
    std::chrono::steady_clock::time_point start_time_;
    std::atomic<bool> running_{false};
    std::atomic<bool> shutdown_requested_{false};
    std::atomic<HealthState> health_{HealthState::Starting};
};

[[nodiscard]] std::int64_t current_process_id() noexcept;
[[nodiscard]] std::uint64_t current_unix_ms() noexcept;

} // namespace firevision::core

#endif // FIREVISION_CORE_SERVICE_BASE_HPP
