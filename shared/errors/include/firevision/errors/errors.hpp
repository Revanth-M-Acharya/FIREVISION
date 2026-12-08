#ifndef FIREVISION_ERRORS_ERRORS_HPP
#define FIREVISION_ERRORS_ERRORS_HPP

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

#include "firevision/time/time.hpp"

namespace firevision::errors {

enum class ErrorCategory : std::uint8_t {
    Configuration = 0U,
    Ipc = 1U,
    DomainValidation = 2U,
    Lifecycle = 3U,
    Timeout = 4U,
    Platform = 5U,
    Internal = 6U
};

enum class ErrorSeverity : std::uint8_t {
    Info = 0U,
    Warning = 1U,
    Recoverable = 2U,
    Critical = 3U,
    Fatal = 4U
};

enum class RecoveryStrategy : std::uint8_t {
    None = 0U,
    Retry = 1U,
    DegradeService = 2U,
    FailClosed = 3U,
    RestartRequired = 4U
};

struct ErrorContext {
    ErrorCategory category{ErrorCategory::Internal};
    ErrorSeverity severity{ErrorSeverity::Recoverable};
    RecoveryStrategy recovery{RecoveryStrategy::FailClosed};
    std::string component{};
    std::string operation{};
    std::string detail{};
    time::Timestamp occurred_at{};
};

/**
 * @brief Structured exception type for FireVision (replaces raw string throws and magic ints).
 */
class FireVisionException final : public std::runtime_error {
public:
    explicit FireVisionException(ErrorContext context)
        : std::runtime_error(format_message(context)), context_(std::move(context)) {}

    [[nodiscard]] const ErrorContext& context() const noexcept {
        return context_;
    }

private:
    static std::string format_message(const ErrorContext& ctx) {
        return "[" + ctx.component + "::" + ctx.operation + "] " + ctx.detail;
    }

    ErrorContext context_;
};

} // namespace firevision::errors

#endif // FIREVISION_ERRORS_ERRORS_HPP
