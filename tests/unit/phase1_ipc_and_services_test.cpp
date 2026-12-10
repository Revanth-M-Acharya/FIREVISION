#include "test_harness.hpp"

#include <cstring>
#include <memory>
#include <queue>
#include <string>
#include <vector>

#include "firevision/ipc/ipc_channel.hpp"
#include "firevision/services/building_state_service.hpp"
#include "firevision/services/configuration_service.hpp"
#include "firevision/services/health_monitor_service.hpp"
#include "firevision/services/ipc_service.hpp"
#include "firevision/services/logger_service.hpp"

namespace {

// Host-only test double for unit/smoke testing service message dispatch.
// Never used in production or QNX binaries.
class InMemoryTestIpcServer final : public firevision::ipc::IIpcServer {
public:
    firevision::core::Status start(const std::string& attach_name) override {
        attached_name = attach_name;
        active = true;
        return firevision::core::Status::success();
    }

    firevision::core::Status poll_once(firevision::ipc::RawMessageHandler handler,
                                       std::uint32_t /*timeout_ms*/) override {
        if (!active) {
            return firevision::core::Status::failure(firevision::core::ErrorCode::NotInitialized,
                                                     "Not active");
        }
        if (pending_requests.empty()) {
            return firevision::core::Status::failure(firevision::core::ErrorCode::Timeout,
                                                     "No pending test messages");
        }
        auto req = std::move(pending_requests.front());
        pending_requests.pop();

        std::vector<std::uint8_t> rep(4096U);
        std::size_t rep_bytes = 0U;
        const auto status = handler(req.data(), req.size(), rep.data(), rep.size(), rep_bytes);
        if (status.ok()) {
            rep.resize(rep_bytes);
            replies.push(std::move(rep));
        }
        return status;
    }

    void stop() noexcept override {
        active = false;
    }

    bool is_active() const noexcept override {
        return active;
    }

    template <typename T>
    void enqueue(const T& msg) {
        std::vector<std::uint8_t> bytes(sizeof(T));
        std::memcpy(bytes.data(), &msg, sizeof(T));
        pending_requests.push(std::move(bytes));
    }

    template <typename T>
    T pop_reply() {
        FV_ASSERT(!replies.empty());
        const auto bytes = std::move(replies.front());
        replies.pop();
        FV_ASSERT(bytes.size() == sizeof(T));
        T out{};
        std::memcpy(&out, bytes.data(), sizeof(T));
        return out;
    }

    std::string attached_name;
    bool active{false};
    std::queue<std::vector<std::uint8_t>> pending_requests;
    std::queue<std::vector<std::uint8_t>> replies;
};

} // namespace

int main() {
    using namespace firevision;

    const auto cfg_loc = config::ConfigLocator::find();
    FV_ASSERT(cfg_loc.ok());
    const std::string dev_cfg = cfg_loc.value().string();

#ifndef __QNXNTO__
    // 1. Verify native QNX IPC factory refuses silent host fallback on non-QNX hosts.
    const auto qnx_srv = ipc::create_qnx_ipc_server();
    FV_ASSERT(!qnx_srv.ok());
    FV_ASSERT(qnx_srv.status().code == core::ErrorCode::UnsupportedPlatform);
#endif

    // 2. Smoke-test BuildingStateService startup, Ping, Status, and shutdown.
    {
        services::BuildingStateService svc;
        auto server = std::make_unique<InMemoryTestIpcServer>();
        auto* raw_srv = server.get();
        FV_ASSERT(svc.start(dev_cfg, std::move(server)).ok());
        FV_ASSERT(svc.state().initialized);
        FV_ASSERT(svc.state().version == 0U);
        FV_ASSERT(raw_srv->attached_name == "firevision/dev/building_state");

        ipc::PingRequest ping{};
        ping.header.type = ipc::MessageType::Ping;
        ping.header.correlation_id = 101U;
        ping.header.payload_bytes =
            static_cast<std::uint32_t>(sizeof(ipc::PingRequest) - sizeof(ipc::MessageHeader));
        ipc::set_fixed_string(ping.sender_name, "SmokeTest");
        raw_srv->enqueue(ping);

        FV_ASSERT(svc.step(10U).ok());
        const auto ping_rep = raw_srv->pop_reply<ipc::PingResponse>();
        FV_ASSERT(ping_rep.reply_code == ipc::ReplyCode::Ok);
        FV_ASSERT(ping_rep.header.correlation_id == 101U);
        FV_ASSERT(ipc::get_fixed_string(ping_rep.responder_name) == "BuildingStateService");

        ipc::StatusRequest status_req{};
        status_req.header.type = ipc::MessageType::Status;
        status_req.header.correlation_id = 102U;
        status_req.header.payload_bytes =
            static_cast<std::uint32_t>(sizeof(ipc::StatusRequest) - sizeof(ipc::MessageHeader));
        raw_srv->enqueue(status_req);

        FV_ASSERT(svc.step(10U).ok());
        const auto status_rep = raw_srv->pop_reply<ipc::StatusResponse>();
        FV_ASSERT(status_rep.running == 1U);
        FV_ASSERT(status_rep.health == core::HealthState::Healthy);
        FV_ASSERT(ipc::get_fixed_string(status_rep.service_name) == "BuildingStateService");

        svc.stop();
        FV_ASSERT(!svc.lifecycle().is_running());
        FV_ASSERT(svc.lifecycle().health() == core::HealthState::Stopped);
        FV_ASSERT(!svc.state().initialized);
    }

    // 3. Smoke-test HealthMonitorService heartbeat tracking & timeout detection.
    {
        services::HealthMonitorService hm;
        auto server = std::make_unique<InMemoryTestIpcServer>();
        auto* raw_srv = server.get();
        FV_ASSERT(hm.start(dev_cfg, std::move(server)).ok());
        FV_ASSERT(hm.heartbeat_timeout_ms() == 3000U);

        ipc::HeartbeatMessage hb{};
        hb.header.type = ipc::MessageType::Heartbeat;
        hb.header.correlation_id = 201U;
        hb.header.payload_bytes =
            static_cast<std::uint32_t>(sizeof(ipc::HeartbeatMessage) - sizeof(ipc::MessageHeader));
        ipc::set_fixed_string(hb.service_name, "LoggerService");
        ipc::set_fixed_string(hb.version, "0.1.0");
        hb.pid = 1234;
        hb.uptime_ms = 500U;
        hb.running = 1U;
        hb.health = core::HealthState::Healthy;
        raw_srv->enqueue(hb);

        FV_ASSERT(hm.step(10U).ok());
        const auto ack = raw_srv->pop_reply<ipc::HeartbeatAck>();
        FV_ASSERT(ack.reply_code == ipc::ReplyCode::Ok);
        FV_ASSERT(hm.tracked_services().count("LoggerService") == 1U);
        FV_ASSERT(!hm.tracked_services().at("LoggerService").timed_out);

        const std::uint64_t recorded_at = hm.tracked_services().at("LoggerService").last_seen_ms;
        hm.evaluate_timeouts(recorded_at + 4000U);
        FV_ASSERT(hm.tracked_services().at("LoggerService").timed_out);
        FV_ASSERT(hm.tracked_services().at("LoggerService").info.health == core::HealthState::Failed);

        hm.stop();
    }

    // 4. Smoke-test ConfigurationService, LoggerService, and IPCService.
    {
        services::ConfigurationService cfg_svc;
        FV_ASSERT(cfg_svc.start(dev_cfg, std::make_unique<InMemoryTestIpcServer>()).ok());
        FV_ASSERT(cfg_svc.is_validated());
        FV_ASSERT(cfg_svc.get_setting("environment").value() == "development");
        cfg_svc.stop();

        services::LoggerService log_svc;
        FV_ASSERT(log_svc.start(std::make_unique<InMemoryTestIpcServer>()).ok());
        log_svc.stop();

        services::IPCService ipc_svc;
        FV_ASSERT(ipc_svc.start(dev_cfg, std::make_unique<InMemoryTestIpcServer>()).ok());
        FV_ASSERT(ipc_svc.endpoint_count() == 1U);
        FV_ASSERT(ipc_svc.register_endpoint("BuildingStateService", "firevision/dev/building_state").ok());
        FV_ASSERT(ipc_svc.lookup_endpoint("BuildingStateService").ok());
        ipc_svc.stop();
    }

    return 0;
}
