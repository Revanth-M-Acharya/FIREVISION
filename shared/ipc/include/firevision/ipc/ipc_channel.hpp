#ifndef FIREVISION_IPC_IPC_CHANNEL_HPP
#define FIREVISION_IPC_IPC_CHANNEL_HPP

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "firevision/core/status.hpp"
#include "firevision/ipc/ipc_types.hpp"

namespace firevision::ipc {

using RawMessageHandler = std::function<core::Status(const void* req_buf,
                                                     std::size_t req_bytes,
                                                     void* rep_buf,
                                                     std::size_t rep_capacity,
                                                     std::size_t& out_rep_bytes)>;

// Abstract IPC server endpoint (implemented with QNX Neutrino name_attach/MsgReceive on QNX).
class IIpcServer {
public:
    virtual ~IIpcServer() = default;

    [[nodiscard]] virtual core::Status start(const std::string& attach_name) = 0;
    [[nodiscard]] virtual core::Status poll_once(RawMessageHandler handler,
                                                 std::uint32_t timeout_ms) = 0;
    virtual void stop() noexcept = 0;
    [[nodiscard]] virtual bool is_active() const noexcept = 0;
};

// Abstract IPC client endpoint (implemented with QNX Neutrino name_open/MsgSend on QNX).
class IIpcClient {
public:
    virtual ~IIpcClient() = default;

    [[nodiscard]] virtual core::Status connect(const std::string& target_name) = 0;
    [[nodiscard]] virtual core::Status send(const void* req_buf,
                                            std::size_t req_bytes,
                                            void* rep_buf,
                                            std::size_t rep_bytes) = 0;
    virtual void close() noexcept = 0;
    [[nodiscard]] virtual bool is_connected() const noexcept = 0;
};

// Factory functions for native QNX Neutrino message-passing endpoints.
// On non-QNX hosts, these return ErrorCode::UnsupportedPlatform (never silent host fallbacks).
[[nodiscard]] core::Result<std::unique_ptr<IIpcServer>> create_qnx_ipc_server();
[[nodiscard]] core::Result<std::unique_ptr<IIpcClient>> create_qnx_ipc_client();

} // namespace firevision::ipc

#endif // FIREVISION_IPC_IPC_CHANNEL_HPP
