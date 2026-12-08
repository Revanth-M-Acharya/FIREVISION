#ifndef FIREVISION_QNX_HEALTH_MONITOR_SERVICE_HPP
#define FIREVISION_QNX_HEALTH_MONITOR_SERVICE_HPP

#include <cstdint>
#include <map>
#include <string>

#include "firevision/ipc/service_runner.hpp"

namespace firevision::services {

struct MonitoredServiceRecord {
    core::ServiceInfo info{};
    std::uint64_t last_seen_ms{0U};
    bool timed_out{false};
};

// Tracks service heartbeats and detects missed heartbeat timeouts (no recovery logic in Phase 1).
class HealthMonitorService final : public ipc::ManagedService {
public:
    HealthMonitorService();

    void record_heartbeat(const ipc::HeartbeatMessage& msg, std::uint64_t now_ms);
    void evaluate_timeouts(std::uint64_t now_ms);

    [[nodiscard]] const std::map<std::string, MonitoredServiceRecord>& tracked_services() const noexcept;
    [[nodiscard]] std::uint32_t heartbeat_timeout_ms() const noexcept;

protected:
    [[nodiscard]] core::Status on_configure(const config::ConfigStore& store) override;
    void on_tick() override;

private:
    std::uint32_t heartbeat_timeout_ms_{3000U};
    std::map<std::string, MonitoredServiceRecord> tracked_;
};

} // namespace firevision::services

#endif // FIREVISION_QNX_HEALTH_MONITOR_SERVICE_HPP
