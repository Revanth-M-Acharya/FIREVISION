#include "firevision/ipc/service_endpoint.hpp"

#include <cstring>

namespace firevision::ipc {

ServiceMessageDispatcher::ServiceMessageDispatcher(const core::ServiceLifecycle& lifecycle,
                                                   std::string detail)
    : lifecycle_(lifecycle), detail_(std::move(detail)) {}

void ServiceMessageDispatcher::set_heartbeat_callback(HeartbeatCallback cb) {
    heartbeat_cb_ = std::move(cb);
}

core::Status ServiceMessageDispatcher::dispatch(const void* req_buf,
                                                std::size_t req_bytes,
                                                void* rep_buf,
                                                std::size_t rep_capacity,
                                                std::size_t& out_rep_bytes) const {
    if (req_buf == nullptr || rep_buf == nullptr || req_bytes < sizeof(MessageHeader)) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "IPC buffer null or smaller than MessageHeader");
    }

    MessageHeader header{};
    std::memcpy(&header, req_buf, sizeof(MessageHeader));

    if (header.magic != kIpcMagic || header.version != kIpcProtocolVersion) {
        return core::Status::failure(core::ErrorCode::IpcError, "Invalid IPC header magic/version");
    }

    if (header.type == MessageType::Ping) {
        if (req_bytes < sizeof(PingRequest) || rep_capacity < sizeof(PingResponse)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Buffer size mismatch for Ping");
        }
        PingRequest req{};
        std::memcpy(&req, req_buf, sizeof(PingRequest));
        const core::Status valid =
            validate_header(req.header, MessageType::Ping, sizeof(PingRequest) - sizeof(MessageHeader));
        if (!valid.ok()) {
            return valid;
        }

        PingResponse rep{};
        rep.header.type = MessageType::Ping;
        rep.header.correlation_id = req.header.correlation_id;
        rep.header.timestamp_ms = core::current_unix_ms();
        rep.header.payload_bytes = static_cast<std::uint32_t>(sizeof(PingResponse) - sizeof(MessageHeader));
        rep.reply_code = ReplyCode::Ok;
        set_fixed_string(rep.responder_name, lifecycle_.name());

        std::memcpy(rep_buf, &rep, sizeof(PingResponse));
        out_rep_bytes = sizeof(PingResponse);
        return core::Status::success();
    }

    if (header.type == MessageType::Status) {
        if (req_bytes < sizeof(StatusRequest) || rep_capacity < sizeof(StatusResponse)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Buffer size mismatch for Status");
        }
        StatusRequest req{};
        std::memcpy(&req, req_buf, sizeof(StatusRequest));
        const core::Status valid = validate_header(
            req.header, MessageType::Status, sizeof(StatusRequest) - sizeof(MessageHeader));
        if (!valid.ok()) {
            return valid;
        }

        const core::ServiceInfo info = lifecycle_.snapshot();
        StatusResponse rep{};
        rep.header.type = MessageType::Status;
        rep.header.correlation_id = req.header.correlation_id;
        rep.header.timestamp_ms = core::current_unix_ms();
        rep.header.payload_bytes =
            static_cast<std::uint32_t>(sizeof(StatusResponse) - sizeof(MessageHeader));
        rep.reply_code = ReplyCode::Ok;
        set_fixed_string(rep.service_name, info.name);
        set_fixed_string(rep.version, info.version);
        rep.pid = info.pid;
        rep.uptime_ms = info.uptime_ms;
        rep.running = info.running ? 1U : 0U;
        rep.health = info.health;
        set_fixed_string(rep.detail, detail_);

        std::memcpy(rep_buf, &rep, sizeof(StatusResponse));
        out_rep_bytes = sizeof(StatusResponse);
        return core::Status::success();
    }

    if (header.type == MessageType::Heartbeat) {
        if (req_bytes < sizeof(HeartbeatMessage) || rep_capacity < sizeof(HeartbeatAck)) {
            return core::Status::failure(core::ErrorCode::InvalidArgument,
                                         "Buffer size mismatch for Heartbeat");
        }
        HeartbeatMessage msg{};
        std::memcpy(&msg, req_buf, sizeof(HeartbeatMessage));
        const core::Status valid = validate_header(
            msg.header, MessageType::Heartbeat, sizeof(HeartbeatMessage) - sizeof(MessageHeader));
        if (!valid.ok()) {
            return valid;
        }

        if (heartbeat_cb_) {
            heartbeat_cb_(msg);
        }

        HeartbeatAck ack{};
        ack.header.type = MessageType::Heartbeat;
        ack.header.correlation_id = msg.header.correlation_id;
        ack.header.timestamp_ms = core::current_unix_ms();
        ack.header.payload_bytes =
            static_cast<std::uint32_t>(sizeof(HeartbeatAck) - sizeof(MessageHeader));
        ack.reply_code = ReplyCode::Ok;
        ack.recorded_at_ms = ack.header.timestamp_ms;

        std::memcpy(rep_buf, &ack, sizeof(HeartbeatAck));
        out_rep_bytes = sizeof(HeartbeatAck);
        return core::Status::success();
    }

    return core::Status::failure(core::ErrorCode::IpcError, "Unsupported IPC message type");
}

} // namespace firevision::ipc
