#ifndef FIREVISION_QNX_GATEWAY_TWIN_GATEWAY_SERVICE_HPP
#define FIREVISION_QNX_GATEWAY_TWIN_GATEWAY_SERVICE_HPP

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/dashboard/dashboard_model.hpp"
#include "firevision/digital_twin/rendering/render_snapshot.hpp"
#include "firevision/time/time.hpp"

namespace firevision::qnx_gateway {

struct TwinGatewayPacket {
    std::uint64_t sequence{0U};
    std::uint64_t bsm_version{0U};
    time::Timestamp generated_at{};
    std::string frame_json{};
    std::string dashboard_json{};
    std::vector<std::uint8_t> frame_binary{};

    TwinGatewayPacket() = default;
    TwinGatewayPacket(const TwinGatewayPacket& other);
    TwinGatewayPacket(TwinGatewayPacket&& other) noexcept = default;
    TwinGatewayPacket& operator=(const TwinGatewayPacket& other);
    TwinGatewayPacket& operator=(TwinGatewayPacket&& other) noexcept = default;
    ~TwinGatewayPacket() = default;
};

// QNX-side bounded IPC Read-Model Projection Service (Phase 4.8).
// Exports immutable Digital Twin frames + Dashboard JSON safely to gateway/ without exposing live dispatch.
class TwinGatewayService final {
public:
    static constexpr std::size_t kDefaultMaxQueueDepth = 64U;

    explicit TwinGatewayService(std::size_t max_queue_depth = kDefaultMaxQueueDepth,
                                std::string service_id = "qnx-twin-gateway");
    ~TwinGatewayService() = default;

    TwinGatewayService(const TwinGatewayService&) = delete;
    TwinGatewayService& operator=(const TwinGatewayService&) = delete;

    void publish(const digital_twin::RenderSnapshot& frame,
                 const digital_twin::DashboardSnapshot& dashboard);

    [[nodiscard]] std::optional<TwinGatewayPacket> poll_next();

    void register_moc_intent_forwarder(
        std::function<core::Status(const digital_twin::OperatorCommandIntent&)> forwarder);

    [[nodiscard]] digital_twin::OperatorCommandReceipt submit_operator_intent(
        const digital_twin::DashboardModel& dashboard_model,
        const digital_twin::OperatorCommandIntent& intent);

    [[nodiscard]] std::size_t queue_depth() const noexcept;
    [[nodiscard]] std::uint64_t published_packets() const noexcept;
    [[nodiscard]] std::uint64_t dropped_packets() const noexcept;
    [[nodiscard]] std::uint64_t forwarded_intents() const noexcept;
    [[nodiscard]] std::uint64_t blocked_intents() const noexcept;

private:
    std::string service_id_;
    std::size_t max_queue_depth_;
    mutable std::mutex mutex_{};
    std::deque<TwinGatewayPacket> queue_{};
    std::function<core::Status(const digital_twin::OperatorCommandIntent&)> forwarder_{};
    std::atomic<std::uint64_t> next_seq_{1U};
    std::atomic<std::uint64_t> published_{0U};
    std::atomic<std::uint64_t> dropped_{0U};
    std::atomic<std::uint64_t> forwarded_{0U};
    std::atomic<std::uint64_t> blocked_{0U};
};

} // namespace firevision::qnx_gateway

#endif // FIREVISION_QNX_GATEWAY_TWIN_GATEWAY_SERVICE_HPP
