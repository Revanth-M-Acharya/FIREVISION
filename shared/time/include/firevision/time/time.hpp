#ifndef FIREVISION_TIME_TIME_HPP
#define FIREVISION_TIME_TIME_HPP

#include <cstdint>

namespace firevision::time {

enum class ClockDomain : std::uint8_t {
    Steady = 0U, ///< Monotonic clock for intervals, timeouts, and uptime.
    System = 1U  ///< Wall-clock Unix epoch time for audit and event timestamps.
};

/**
 * @brief Strongly typed time duration in milliseconds/nanoseconds.
 */
class Duration {
public:
    constexpr Duration() noexcept = default;
    explicit constexpr Duration(std::int64_t nanoseconds) noexcept : ns_(nanoseconds) {}

    [[nodiscard]] static constexpr Duration from_nanoseconds(std::int64_t ns) noexcept {
        return Duration(ns);
    }
    [[nodiscard]] static constexpr Duration from_milliseconds(std::int64_t ms) noexcept {
        return Duration(ms * 1000000LL);
    }
    [[nodiscard]] static constexpr Duration from_seconds(std::int64_t sec) noexcept {
        return Duration(sec * 1000000000LL);
    }

    [[nodiscard]] constexpr std::int64_t nanoseconds() const noexcept { return ns_; }
    [[nodiscard]] constexpr std::int64_t milliseconds() const noexcept { return ns_ / 1000000LL; }

    [[nodiscard]] constexpr bool operator==(const Duration& other) const noexcept { return ns_ == other.ns_; }
    [[nodiscard]] constexpr bool operator!=(const Duration& other) const noexcept { return ns_ != other.ns_; }
    [[nodiscard]] constexpr bool operator<(const Duration& other) const noexcept { return ns_ < other.ns_; }
    [[nodiscard]] constexpr bool operator<=(const Duration& other) const noexcept { return ns_ <= other.ns_; }
    [[nodiscard]] constexpr bool operator>(const Duration& other) const noexcept { return ns_ > other.ns_; }
    [[nodiscard]] constexpr bool operator>=(const Duration& other) const noexcept { return ns_ >= other.ns_; }

private:
    std::int64_t ns_{0};
};

/**
 * @brief Strongly typed timestamp tagged with its clock domain.
 */
class Timestamp {
public:
    constexpr Timestamp() noexcept = default;
    constexpr Timestamp(std::uint64_t nanoseconds_since_epoch, ClockDomain domain) noexcept
        : ns_(nanoseconds_since_epoch), domain_(domain) {}

    [[nodiscard]] constexpr std::uint64_t nanoseconds() const noexcept { return ns_; }
    [[nodiscard]] constexpr std::uint64_t milliseconds() const noexcept { return ns_ / 1000000ULL; }
    [[nodiscard]] constexpr ClockDomain domain() const noexcept { return domain_; }

    [[nodiscard]] constexpr Duration elapsed_since(const Timestamp& earlier) const noexcept {
        if (ns_ >= earlier.ns_) {
            return Duration::from_nanoseconds(static_cast<std::int64_t>(ns_ - earlier.ns_));
        }
        return Duration::from_nanoseconds(-static_cast<std::int64_t>(earlier.ns_ - ns_));
    }

    [[nodiscard]] constexpr bool operator==(const Timestamp& other) const noexcept {
        return ns_ == other.ns_ && domain_ == other.domain_;
    }
    [[nodiscard]] constexpr bool operator<(const Timestamp& other) const noexcept {
        return ns_ < other.ns_;
    }

private:
    std::uint64_t ns_{0U};
    ClockDomain domain_{ClockDomain::Steady};
};

/**
 * @brief Abstract clock interface isolating std::chrono from FireVision services.
 */
class Clock {
public:
    virtual ~Clock() = default;
    [[nodiscard]] virtual Timestamp now() const noexcept = 0;
    [[nodiscard]] virtual ClockDomain domain() const noexcept = 0;
};

/**
 * @brief Monotonic clock implementation for deterministic timeouts and uptimes.
 */
class SteadyClock final : public Clock {
public:
    [[nodiscard]] Timestamp now() const noexcept override;
    [[nodiscard]] ClockDomain domain() const noexcept override { return ClockDomain::Steady; }
};

/**
 * @brief Wall-clock system time implementation for audit/event timestamps.
 */
class SystemClock final : public Clock {
public:
    [[nodiscard]] Timestamp now() const noexcept override;
    [[nodiscard]] ClockDomain domain() const noexcept override { return ClockDomain::System; }
};

/**
 * @brief Injectable time provider giving services access to both steady and system clocks.
 */
class TimeProvider {
public:
    virtual ~TimeProvider() = default;
    [[nodiscard]] virtual const Clock& steady_clock() const noexcept = 0;
    [[nodiscard]] virtual const Clock& system_clock() const noexcept = 0;
};

/**
 * @brief Default production TimeProvider backed by SteadyClock and SystemClock.
 */
class DefaultTimeProvider final : public TimeProvider {
public:
    [[nodiscard]] const Clock& steady_clock() const noexcept override { return steady_; }
    [[nodiscard]] const Clock& system_clock() const noexcept override { return system_; }

private:
    SteadyClock steady_{};
    SystemClock system_{};
};

} // namespace firevision::time

#endif // FIREVISION_TIME_TIME_HPP
