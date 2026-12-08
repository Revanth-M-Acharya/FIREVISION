#ifndef FIREVISION_IPC_IPC_TYPES_HPP
#define FIREVISION_IPC_IPC_TYPES_HPP

#include <array>
#include <cstddef>
#include <cstdint>

#include "firevision/core/status.hpp"

namespace firevision::ipc {

inline constexpr std::uint32_t kIpcMagic = 0x46564950U; // "FVIP"
inline constexpr std::uint16_t kIpcProtocolVersion = 1U;
inline constexpr std::size_t kServiceNameMaxLen = 48U;
inline constexpr std::size_t kVersionStringMaxLen = 16U;
inline constexpr std::size_t kDetailMaxLen = 64U;

enum class MessageType : std::uint16_t {
    Ping = 1U,
    Status = 2U,
    Heartbeat = 3U
};

enum class ReplyCode : std::uint32_t {
    Ok = 0U,
    InvalidHeader = 1U,
    UnsupportedType = 2U,
    ServiceError = 3U
};

struct MessageHeader {
    std::uint32_t magic{kIpcMagic};
    std::uint16_t version{kIpcProtocolVersion};
    MessageType type{MessageType::Ping};
    std::uint32_t correlation_id{0U};
    std::uint64_t timestamp_ms{0U};
    std::uint32_t payload_bytes{0U};
};

struct PingRequest {
    MessageHeader header{};
    std::array<char, kServiceNameMaxLen> sender_name{};
};

struct PingResponse {
    MessageHeader header{};
    ReplyCode reply_code{ReplyCode::Ok};
    std::array<char, kServiceNameMaxLen> responder_name{};
};

struct StatusRequest {
    MessageHeader header{};
    std::array<char, kServiceNameMaxLen> requester_name{};
};

struct StatusResponse {
    MessageHeader header{};
    ReplyCode reply_code{ReplyCode::Ok};
    std::array<char, kServiceNameMaxLen> service_name{};
    std::array<char, kVersionStringMaxLen> version{};
    std::int64_t pid{0};
    std::uint64_t uptime_ms{0U};
    std::uint8_t running{0U};
    core::HealthState health{core::HealthState::Starting};
    std::array<char, kDetailMaxLen> detail{};
};

struct HeartbeatMessage {
    MessageHeader header{};
    std::array<char, kServiceNameMaxLen> service_name{};
    std::array<char, kVersionStringMaxLen> version{};
    std::int64_t pid{0};
    std::uint64_t uptime_ms{0U};
    std::uint8_t running{0U};
    core::HealthState health{core::HealthState::Starting};
};

struct HeartbeatAck {
    MessageHeader header{};
    ReplyCode reply_code{ReplyCode::Ok};
    std::uint64_t recorded_at_ms{0U};
};

[[nodiscard]] core::Status validate_header(const MessageHeader& header,
                                           MessageType expected_type,
                                           std::size_t expected_payload_bytes) noexcept;

void copy_fixed_string(const std::string& src, char* dst, std::size_t dst_size) noexcept;

template <std::size_t N>
void set_fixed_string(std::array<char, N>& dst, const std::string& src) noexcept {
    copy_fixed_string(src, dst.data(), N);
}

template <std::size_t N>
[[nodiscard]] std::string get_fixed_string(const std::array<char, N>& src) {
    std::size_t len = 0U;
    while (len < N && src[len] != '\0') {
        ++len;
    }
    return std::string(src.data(), len);
}

} // namespace firevision::ipc

#endif // FIREVISION_IPC_IPC_TYPES_HPP
