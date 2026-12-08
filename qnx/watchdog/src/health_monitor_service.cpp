#include "firevision/services/health_monitor_service.hpp"

namespace firevision::services {

HealthMonitorService::HealthMonitorService()
    : ipc::ManagedService("HealthMonitorService", "health_monitor") {
    dispatcher().set_heartbeat_callback([this](const ipc::HeartbeatMessage& msg) {
        record_heartbeat(msg, core::current_unix_ms());
    });
}

core::Status HealthMonitorService::on_configure(const config::ConfigStore& store) {
    const auto timeout_res = store.get_uint32("heartbeat_timeout_ms");
    if (!timeout_res.ok()) {
        return timeout_res.status();
    }
    heartbeat_timeout_ms_ = timeout_res.value();
    return core::Status::success();
}

void HealthMonitorService::record_heartbeat(const ipc::HeartbeatMessage& msg,
                                            std::uint64_t now_ms) {
    const std::string svc_name = ipc::get_fixed_string(msg.service_name);
    if (svc_name.empty()) {
        logger().warn("InvalidHeartbeat", "Received heartbeat with empty service name");
        return;
    }

    MonitoredServiceRecord& rec = tracked_[svc_name];
    rec.info.name = svc_name;
    rec.info.version = ipc::get_fixed_string(msg.version);
    rec.info.pid = msg.pid;
    rec.info.uptime_ms = msg.uptime_ms;
    rec.info.running = (msg.running != 0U);
    rec.info.health = msg.health;
    rec.last_seen_ms = now_ms;
    rec.timed_out = false;
}

void HealthMonitorService::evaluate_timeouts(std::uint64_t now_ms) {
    for (auto& [name, rec] : tracked_) {
        if (now_ms >= rec.last_seen_ms &&
            (now_ms - rec.last_seen_ms) > heartbeat_timeout_ms_) {
            if (!rec.timed_out) {
                rec.timed_out = true;
                rec.info.health = core::HealthState::Failed;
                rec.info.running = false;
                logger().error("HeartbeatTimeout", "Missed heartbeat for service: " + name);
            }
        }
    }
}

void HealthMonitorService::on_tick() {
    evaluate_timeouts(core::current_unix_ms());
}

const std::map<std::string, MonitoredServiceRecord>&
HealthMonitorService::tracked_services() const noexcept {
    return tracked_;
}

std::uint32_t HealthMonitorService::heartbeat_timeout_ms() const noexcept {
    return heartbeat_timeout_ms_;
}

} // namespace firevision::services
