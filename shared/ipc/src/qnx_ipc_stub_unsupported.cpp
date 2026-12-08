#include "firevision/ipc/ipc_channel.hpp"

namespace firevision::ipc {

core::Result<std::unique_ptr<IIpcServer>> create_qnx_ipc_server() {
    return core::Status::failure(
        core::ErrorCode::UnsupportedPlatform,
        "Native QNX IPC requires QNX Neutrino (__QNXNTO__); host fallback is prohibited.");
}

core::Result<std::unique_ptr<IIpcClient>> create_qnx_ipc_client() {
    return core::Status::failure(
        core::ErrorCode::UnsupportedPlatform,
        "Native QNX IPC requires QNX Neutrino (__QNXNTO__); host fallback is prohibited.");
}

} // namespace firevision::ipc
