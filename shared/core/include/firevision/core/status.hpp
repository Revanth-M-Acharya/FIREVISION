#ifndef FIREVISION_CORE_STATUS_HPP
#define FIREVISION_CORE_STATUS_HPP

#include <cstdint>
#include <string>
#include <utility>

namespace firevision::core {

enum class ErrorCode : std::uint32_t {
    Ok = 0U,
    InvalidArgument = 1U,
    NotFound = 2U,
    AlreadyExists = 3U,
    ConfigLoadFailed = 4U,
    ConfigValidationFailed = 5U,
    IpcError = 6U,
    Timeout = 7U,
    NotInitialized = 8U,
    InternalError = 9U,
    UnsupportedPlatform = 10U
};

inline constexpr const char* to_string(ErrorCode code) noexcept {
    switch (code) {
        case ErrorCode::Ok:
            return "OK";
        case ErrorCode::InvalidArgument:
            return "INVALID_ARGUMENT";
        case ErrorCode::NotFound:
            return "NOT_FOUND";
        case ErrorCode::AlreadyExists:
            return "ALREADY_EXISTS";
        case ErrorCode::ConfigLoadFailed:
            return "CONFIG_LOAD_FAILED";
        case ErrorCode::ConfigValidationFailed:
            return "CONFIG_VALIDATION_FAILED";
        case ErrorCode::IpcError:
            return "IPC_ERROR";
        case ErrorCode::Timeout:
            return "TIMEOUT";
        case ErrorCode::NotInitialized:
            return "NOT_INITIALIZED";
        case ErrorCode::InternalError:
            return "INTERNAL_ERROR";
        case ErrorCode::UnsupportedPlatform:
            return "UNSUPPORTED_PLATFORM";
    }
    return "UNKNOWN";
}

enum class HealthState : std::uint8_t {
    Starting = 0U,
    Healthy = 1U,
    Degraded = 2U,
    Recovering = 3U,
    Failed = 4U,
    Stopped = 5U
};

inline constexpr const char* to_string(HealthState state) noexcept {
    switch (state) {
        case HealthState::Starting:
            return "STARTING";
        case HealthState::Healthy:
            return "HEALTHY";
        case HealthState::Degraded:
            return "DEGRADED";
        case HealthState::Recovering:
            return "RECOVERING";
        case HealthState::Failed:
            return "FAILED";
        case HealthState::Stopped:
            return "STOPPED";
    }
    return "UNKNOWN";
}

struct Status {
    ErrorCode code{ErrorCode::Ok};
    std::string message{};

    [[nodiscard]] bool ok() const noexcept {
        return code == ErrorCode::Ok;
    }

    static Status success() {
        return Status{ErrorCode::Ok, {}};
    }

    static Status failure(ErrorCode err, std::string msg) {
        return Status{err, std::move(msg)};
    }
};

template <typename T>
class Result {
public:
    Result(T value) : value_(std::move(value)), status_(Status::success()) {}
    Result(Status error_status) : value_{}, status_(std::move(error_status)) {}

    [[nodiscard]] bool ok() const noexcept {
        return status_.ok();
    }

    [[nodiscard]] const Status& status() const noexcept {
        return status_;
    }

    [[nodiscard]] const T& value() const& {
        return value_;
    }

    [[nodiscard]] T& value() & {
        return value_;
    }

    [[nodiscard]] T&& value() && {
        return std::move(value_);
    }

private:
    T value_;
    Status status_;
};

struct ServiceInfo {
    std::string name{};
    std::string version{};
    std::int64_t pid{0};
    std::uint64_t uptime_ms{0U};
    bool running{false};
    HealthState health{HealthState::Starting};
};

} // namespace firevision::core

#endif // FIREVISION_CORE_STATUS_HPP
