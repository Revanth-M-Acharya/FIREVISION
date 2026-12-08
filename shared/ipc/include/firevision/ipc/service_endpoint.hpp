#ifndef FIREVISION_IPC_SERVICE_ENDPOINT_HPP
#define FIREVISION_IPC_SERVICE_ENDPOINT_HPP

#include <cstddef>
#include <functional>
#include <string>

#include "firevision/core/service_base.hpp"
#include "firevision/core/status.hpp"
#include "firevision/ipc/ipc_types.hpp"

namespace firevision::ipc {

using HeartbeatCallback = std::function<void(const HeartbeatMessage&)>;

// Shared request dispatcher for standard Ping, Status, and Heartbeat IPC messages.
// Eliminates duplicated message-handling code across independent QNX services.
class ServiceMessageDispatcher {
public:
    explicit ServiceMessageDispatcher(const core::ServiceLifecycle& lifecycle,
                                      std::string detail = "Phase 1 infrastructure active");

    void set_heartbeat_callback(HeartbeatCallback cb);

    [[nodiscard]] core::Status dispatch(const void* req_buf,
                                        std::size_t req_bytes,
                                        void* rep_buf,
                                        std::size_t rep_capacity,
                                        std::size_t& out_rep_bytes) const;

private:
    const core::ServiceLifecycle& lifecycle_;
    std::string detail_;
    HeartbeatCallback heartbeat_cb_{};
};

} // namespace firevision::ipc

#endif // FIREVISION_IPC_SERVICE_ENDPOINT_HPP
