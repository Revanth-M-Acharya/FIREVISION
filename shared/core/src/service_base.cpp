#if defined(__QNXNTO__) && !defined(_QNX_SOURCE)
#define _QNX_SOURCE
#endif
#if !defined(__APPLE__) && (!defined(_POSIX_C_SOURCE) || (_POSIX_C_SOURCE < 200809L))
#undef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "firevision/core/service_base.hpp"

#include <unistd.h>

namespace firevision::core {

std::int64_t current_process_id() noexcept {
    return static_cast<std::int64_t>(::getpid());
}

ServiceLifecycle::ServiceLifecycle(std::string service_name, std::string version)
    : name_(std::move(service_name)),
      version_(std::move(version)),
      pid_(current_process_id()),
      start_time_(std::chrono::steady_clock::now()) {}

void ServiceLifecycle::mark_starting() noexcept {
    health_.store(HealthState::Starting, std::memory_order_relaxed);
    running_.store(true, std::memory_order_relaxed);
    shutdown_requested_.store(false, std::memory_order_relaxed);
    start_time_ = std::chrono::steady_clock::now();
}

void ServiceLifecycle::mark_healthy() noexcept {
    running_.store(true, std::memory_order_relaxed);
    health_.store(HealthState::Healthy, std::memory_order_relaxed);
}

void ServiceLifecycle::mark_degraded() noexcept {
    health_.store(HealthState::Degraded, std::memory_order_relaxed);
}

void ServiceLifecycle::mark_failed() noexcept {
    running_.store(false, std::memory_order_relaxed);
    health_.store(HealthState::Failed, std::memory_order_relaxed);
}

void ServiceLifecycle::request_shutdown() noexcept {
    shutdown_requested_.store(true, std::memory_order_relaxed);
}

void ServiceLifecycle::mark_stopped() noexcept {
    running_.store(false, std::memory_order_relaxed);
    health_.store(HealthState::Stopped, std::memory_order_relaxed);
}

bool ServiceLifecycle::is_running() const noexcept {
    return running_.load(std::memory_order_relaxed);
}

bool ServiceLifecycle::shutdown_requested() const noexcept {
    return shutdown_requested_.load(std::memory_order_relaxed);
}

HealthState ServiceLifecycle::health() const noexcept {
    return health_.load(std::memory_order_relaxed);
}

std::uint64_t ServiceLifecycle::uptime_ms() const noexcept {
    const auto now = std::chrono::steady_clock::now();
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start_time_);
    if (elapsed.count() < 0) {
        return 0U;
    }
    return static_cast<std::uint64_t>(elapsed.count());
}

std::int64_t ServiceLifecycle::pid() const noexcept {
    return pid_;
}

const std::string& ServiceLifecycle::name() const noexcept {
    return name_;
}

const std::string& ServiceLifecycle::version() const noexcept {
    return version_;
}

ServiceInfo ServiceLifecycle::snapshot() const {
    ServiceInfo info;
    info.name = name_;
    info.version = version_;
    info.pid = pid_;
    info.uptime_ms = uptime_ms();
    info.running = is_running();
    info.health = health();
    return info;
}

std::uint64_t current_unix_ms() noexcept {
    const auto now = std::chrono::system_clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch());
    if (ms.count() < 0) {
        return 0U;
    }
    return static_cast<std::uint64_t>(ms.count());
}

} // namespace firevision::core
