#include "firevision/qnx_gateway/twin_gateway_service.hpp"

#include <algorithm>
#include <utility>

#include "firevision/digital_twin/serialization/digital_twin_codec.hpp"
#include "firevision/digital_twin/serialization/export_manager.hpp"

namespace firevision::qnx_gateway {

namespace {

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& x : src) {
        dst.push_back(x);
    }
}

} // namespace

TwinGatewayPacket::TwinGatewayPacket(const TwinGatewayPacket& other)
    : sequence(other.sequence),
      bsm_version(other.bsm_version),
      generated_at(other.generated_at),
      frame_json(other.frame_json),
      dashboard_json(other.dashboard_json) {
    copy_vec(frame_binary, other.frame_binary);
}

TwinGatewayPacket& TwinGatewayPacket::operator=(const TwinGatewayPacket& other) {
    if (this == &other) {
        return *this;
    }
    sequence = other.sequence;
    bsm_version = other.bsm_version;
    generated_at = other.generated_at;
    frame_json = other.frame_json;
    dashboard_json = other.dashboard_json;
    copy_vec(frame_binary, other.frame_binary);
    return *this;
}

TwinGatewayService::TwinGatewayService(std::size_t max_queue_depth, std::string service_id)
    : service_id_(service_id.empty() ? "qnx-twin-gateway" : std::move(service_id)),
      max_queue_depth_(std::max<std::size_t>(1U, max_queue_depth)) {}

void TwinGatewayService::publish(const digital_twin::RenderSnapshot& frame,
                                 const digital_twin::DashboardSnapshot& dashboard) {
    TwinGatewayPacket pkt;
    pkt.sequence = next_seq_.fetch_add(1U, std::memory_order_relaxed);
    pkt.bsm_version = frame.bsm_version;
    pkt.generated_at = frame.generated_at;
    pkt.frame_json = digital_twin::ExportManager::export_json_frame(frame);
    pkt.dashboard_json = digital_twin::ExportManager::export_json_dashboard(dashboard);
    pkt.frame_binary = digital_twin::DigitalTwinBinaryCodec::serialize_snapshot(frame);

    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.size() >= max_queue_depth_) {
        queue_.pop_front();
        dropped_.fetch_add(1U, std::memory_order_relaxed);
    }
    queue_.push_back(std::move(pkt));
    published_.fetch_add(1U, std::memory_order_relaxed);
}

std::optional<TwinGatewayPacket> TwinGatewayService::poll_next() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.empty()) {
        return std::nullopt;
    }
    TwinGatewayPacket pkt = std::move(queue_.front());
    queue_.pop_front();
    return pkt;
}

void TwinGatewayService::register_moc_intent_forwarder(
    std::function<core::Status(const digital_twin::OperatorCommandIntent&)> forwarder) {
    std::lock_guard<std::mutex> lock(mutex_);
    forwarder_ = std::move(forwarder);
}

digital_twin::OperatorCommandReceipt TwinGatewayService::submit_operator_intent(
    const digital_twin::DashboardModel& dashboard_model,
    const digital_twin::OperatorCommandIntent& intent) {
    auto receipt = dashboard_model.request_operator_command(intent);
    if (!receipt.accepted) {
        blocked_.fetch_add(1U, std::memory_order_relaxed);
        return receipt;
    }

    std::function<core::Status(const digital_twin::OperatorCommandIntent&)> cb;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cb = forwarder_;
    }
    if (cb) {
        const auto st = cb(intent);
        if (!st.ok()) {
            receipt.accepted = false;
            receipt.message = st.message;
            return receipt;
        }
    }
    forwarded_.fetch_add(1U, std::memory_order_relaxed);
    return receipt;
}

std::size_t TwinGatewayService::queue_depth() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
}

std::uint64_t TwinGatewayService::published_packets() const noexcept {
    return published_.load(std::memory_order_relaxed);
}

std::uint64_t TwinGatewayService::dropped_packets() const noexcept {
    return dropped_.load(std::memory_order_relaxed);
}

std::uint64_t TwinGatewayService::forwarded_intents() const noexcept {
    return forwarded_.load(std::memory_order_relaxed);
}

std::uint64_t TwinGatewayService::blocked_intents() const noexcept {
    return blocked_.load(std::memory_order_relaxed);
}

} // namespace firevision::qnx_gateway
