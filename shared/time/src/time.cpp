#include "firevision/time/time.hpp"

#include <chrono>

namespace firevision::time {

Timestamp SteadyClock::now() const noexcept {
    const auto tp = std::chrono::steady_clock::now().time_since_epoch();
    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(tp).count();
    return Timestamp(ns < 0 ? 0ULL : static_cast<std::uint64_t>(ns), ClockDomain::Steady);
}

Timestamp SystemClock::now() const noexcept {
    const auto tp = std::chrono::system_clock::now().time_since_epoch();
    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(tp).count();
    return Timestamp(ns < 0 ? 0ULL : static_cast<std::uint64_t>(ns), ClockDomain::System);
}

} // namespace firevision::time
