#include "firevision/ipc/ipc_types.hpp"

#include <algorithm>
#include <cstring>

namespace firevision::ipc {

core::Status validate_header(const MessageHeader& header,
                             MessageType expected_type,
                             std::size_t expected_payload_bytes) noexcept {
    if (header.magic != kIpcMagic) {
        return core::Status::failure(core::ErrorCode::IpcError, "Invalid IPC magic");
    }
    if (header.version != kIpcProtocolVersion) {
        return core::Status::failure(core::ErrorCode::IpcError, "Unsupported IPC version");
    }
    if (header.type != expected_type) {
        return core::Status::failure(core::ErrorCode::IpcError, "Unexpected IPC message type");
    }
    if (header.payload_bytes != expected_payload_bytes) {
        return core::Status::failure(core::ErrorCode::IpcError, "Unexpected IPC payload size");
    }
    return core::Status::success();
}

void copy_fixed_string(const std::string& src, char* dst, std::size_t dst_size) noexcept {
    if (dst == nullptr || dst_size == 0U) {
        return;
    }
    std::memset(dst, 0, dst_size);
    const std::size_t copy_len = std::min(src.size(), dst_size - 1U);
    if (copy_len > 0U) {
        std::memcpy(dst, src.data(), copy_len);
    }
}

} // namespace firevision::ipc
