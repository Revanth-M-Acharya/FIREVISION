#if defined(__QNXNTO__) && !defined(_QNX_SOURCE)
#define _QNX_SOURCE
#endif
#if !defined(__APPLE__) && (!defined(_POSIX_C_SOURCE) || (_POSIX_C_SOURCE < 200809L))
#undef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "firevision/time/time_sync.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <time.h>

#if defined(__QNXNTO__)
#include <sys/neutrino.h>
#endif

namespace firevision::time {

bool TimeSyncMetadata::is_valid() const noexcept {
    if (clock_id.empty() || source.empty() || sequence_number == 0U) {
        return false;
    }
    if (monotonic_time.domain() != ClockDomain::Steady) {
        return false;
    }
    if (latency.nanoseconds() < 0) {
        return false;
    }
    if (!std::isfinite(confidence) || confidence < 0.0 || confidence > 1.0) {
        return false;
    }
    return true;
}

// ============================================================================
// SimulationClock
// ============================================================================

SimulationClock::SimulationClock(ClockId id,
                                 std::uint64_t initial_ns,
                                 ClockDomain domain,
                                 ClockSyncStatus status)
    : clock_id_(std::move(id)),
      domain_(domain),
      ns_(initial_ns),
      sync_status_(status) {}

Timestamp SimulationClock::now() const noexcept {
    return Timestamp(ns_.load(std::memory_order_acquire), domain_);
}

ClockSyncStatus SimulationClock::sync_status() const noexcept {
    return sync_status_.load(std::memory_order_acquire);
}

void SimulationClock::set_time(Timestamp ts) noexcept {
    ns_.store(ts.nanoseconds(), std::memory_order_release);
}

void SimulationClock::advance_by(Duration delta) noexcept {
    if (delta.nanoseconds() <= 0) {
        return;
    }
    ns_.fetch_add(static_cast<std::uint64_t>(delta.nanoseconds()), std::memory_order_acq_rel);
}

void SimulationClock::set_sync_status(ClockSyncStatus status) noexcept {
    sync_status_.store(status, std::memory_order_release);
}

// ============================================================================
// RealClock
// ============================================================================

RealClock::RealClock(ClockId id, ClockDomain domain, ClockSyncStatus initial_status)
    : clock_id_(std::move(id)), domain_(domain), sync_status_(initial_status) {}

Timestamp RealClock::now() const noexcept {
    if (domain_ == ClockDomain::Steady) {
        const auto tp = std::chrono::steady_clock::now().time_since_epoch();
        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(tp).count();
        return Timestamp(ns < 0 ? 0ULL : static_cast<std::uint64_t>(ns), ClockDomain::Steady);
    }
    const auto tp = std::chrono::system_clock::now().time_since_epoch();
    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(tp).count();
    return Timestamp(ns < 0 ? 0ULL : static_cast<std::uint64_t>(ns), ClockDomain::System);
}

ClockSyncStatus RealClock::sync_status() const noexcept {
    return sync_status_.load(std::memory_order_acquire);
}

void RealClock::set_sync_status(ClockSyncStatus status) noexcept {
    sync_status_.store(status, std::memory_order_release);
}

// ============================================================================
// ReplayClock
// ============================================================================

ReplayClock::ReplayClock(ClockId id,
                         std::uint64_t start_ns,
                         double playback_rate,
                         ClockDomain domain)
    : clock_id_(std::move(id)),
      domain_(domain),
      current_ns_(start_ns),
      playback_rate_(playback_rate > 0.0 && std::isfinite(playback_rate) ? playback_rate : 1.0) {}

Timestamp ReplayClock::now() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return Timestamp(current_ns_, domain_);
}

ClockSyncStatus ReplayClock::sync_status() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return sync_status_;
}

void ReplayClock::seek(Timestamp ts) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    current_ns_ = ts.nanoseconds();
}

void ReplayClock::advance_to(Timestamp ts) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!paused_ && ts.nanoseconds() > current_ns_) {
        current_ns_ = ts.nanoseconds();
    }
}

void ReplayClock::step_by(Duration recorded_delta) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (paused_ || recorded_delta.nanoseconds() <= 0) {
        return;
    }
    const double scaled =
        static_cast<double>(recorded_delta.nanoseconds()) * playback_rate_;
    if (scaled > 0.0 && std::isfinite(scaled)) {
        current_ns_ += static_cast<std::uint64_t>(scaled);
    }
}

void ReplayClock::set_playback_rate(double rate) noexcept {
    if (rate <= 0.0 || !std::isfinite(rate)) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    playback_rate_ = rate;
}

void ReplayClock::pause() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    paused_ = true;
}

void ReplayClock::resume() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    paused_ = false;
}

bool ReplayClock::is_paused() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return paused_;
}

double ReplayClock::playback_rate() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return playback_rate_;
}

void ReplayClock::set_sync_status(ClockSyncStatus status) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    sync_status_ = status;
}

// ============================================================================
// QnxClock
// ============================================================================

QnxClock::QnxClock(ClockId id, ClockDomain domain, ClockSyncStatus initial_status)
    : clock_id_(std::move(id)), domain_(domain), sync_status_(initial_status) {}

bool QnxClock::is_native_qnx_kernel_clock() noexcept {
#if defined(__QNXNTO__)
    return true;
#else
    return false;
#endif
}

Timestamp QnxClock::now() const noexcept {
#if defined(__QNXNTO__)
    struct timespec ts{};
    const clockid_t clk = (domain_ == ClockDomain::Steady) ? CLOCK_MONOTONIC : CLOCK_REALTIME;
    if (::clock_gettime(clk, &ts) == 0) {
        const std::uint64_t ns =
            (static_cast<std::uint64_t>(ts.tv_sec) * 1000000000ULL) +
            static_cast<std::uint64_t>(ts.tv_nsec);
        return Timestamp(ns, domain_);
    }
#endif
    if (domain_ == ClockDomain::Steady) {
        const auto tp = std::chrono::steady_clock::now().time_since_epoch();
        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(tp).count();
        return Timestamp(ns < 0 ? 0ULL : static_cast<std::uint64_t>(ns), ClockDomain::Steady);
    }
    const auto tp = std::chrono::system_clock::now().time_since_epoch();
    const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(tp).count();
    return Timestamp(ns < 0 ? 0ULL : static_cast<std::uint64_t>(ns), ClockDomain::System);
}

ClockSyncStatus QnxClock::sync_status() const noexcept {
    return sync_status_.load(std::memory_order_acquire);
}

void QnxClock::set_sync_status(ClockSyncStatus status) noexcept {
    sync_status_.store(status, std::memory_order_release);
}

// ============================================================================
// ClockSynchronizer
// ============================================================================

ClockSynchronizer::ClockSynchronizer(Duration max_synchronized_offset, Duration fault_threshold)
    : max_sync_offset_(max_synchronized_offset), fault_threshold_(fault_threshold) {}

void ClockSynchronizer::record_sample(const SyncObservation& obs) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    ++report_.sample_count;
    report_.last_rtt = obs.round_trip_delay;

    const std::int64_t raw_offset_ns =
        obs.reference_time.elapsed_since(obs.local_time).nanoseconds();
    const std::int64_t abs_offset_ns = raw_offset_ns < 0 ? -raw_offset_ns : raw_offset_ns;

    if (report_.sample_count == 1U) {
        report_.estimated_offset_ns = raw_offset_ns;
    } else {
        // Exponential smoothing (alpha = 0.25) avoids single-packet outlier jumps
        report_.estimated_offset_ns =
            (report_.estimated_offset_ns * 3 + raw_offset_ns) / 4;
    }

    const std::int64_t half_rtt_ns = std::max<std::int64_t>(0, obs.round_trip_delay.nanoseconds() / 2);
    const std::int64_t err_ns = abs_offset_ns + half_rtt_ns;
    if (err_ns > report_.max_abs_error.nanoseconds()) {
        report_.max_abs_error = Duration::from_nanoseconds(err_ns);
    }

    if (obs.round_trip_delay.nanoseconds() < 0 ||
        abs_offset_ns > fault_threshold_.nanoseconds()) {
        report_.status = ClockSyncStatus::Faulted;
        report_.sync_confidence = 0.0;
        return;
    }

    if (abs_offset_ns <= max_sync_offset_.nanoseconds()) {
        report_.status = (report_.sample_count >= 2U) ? ClockSyncStatus::Synchronized
                                                      : ClockSyncStatus::Synchronizing;
        const double denom = static_cast<double>(
            std::max<std::int64_t>(1, max_sync_offset_.nanoseconds()));
        report_.sync_confidence = std::clamp(1.0 - (static_cast<double>(abs_offset_ns) / (2.0 * denom)),
                                             0.5, 1.0);
    } else {
        report_.status = ClockSyncStatus::Degraded;
        report_.sync_confidence = 0.35;
    }
}

void ClockSynchronizer::mark_holdover() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (report_.status == ClockSyncStatus::Synchronized ||
        report_.status == ClockSyncStatus::Degraded) {
        report_.status = ClockSyncStatus::Holdover;
        report_.sync_confidence = std::min(report_.sync_confidence, 0.5);
    }
}

void ClockSynchronizer::reset() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    report_ = ClockSyncReport{};
}

ClockSyncReport ClockSynchronizer::report() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return report_;
}

Timestamp ClockSynchronizer::adjust_to_reference(const Timestamp& local_ts) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::int64_t adjusted =
        static_cast<std::int64_t>(local_ts.nanoseconds()) + report_.estimated_offset_ns;
    return Timestamp(adjusted < 0 ? 0ULL : static_cast<std::uint64_t>(adjusted), local_ts.domain());
}

// ============================================================================
// SynchronizedTimeProvider
// ============================================================================

SynchronizedTimeProvider::SynchronizedTimeProvider(
    const SynchronizedClock& primary_clock,
    const SynchronizedClock& monotonic_clock,
    const ClockSynchronizer* synchronizer) noexcept
    : primary_clock_(primary_clock),
      monotonic_clock_(monotonic_clock),
      synchronizer_(synchronizer) {}

TimeSyncMetadata SynchronizedTimeProvider::stamp_update(const std::string& source,
                                                        std::uint64_t sequence_number,
                                                        const Timestamp& origin_timestamp,
                                                        double confidence) const {
    const Timestamp ts_now = primary_clock_.now();
    const Timestamp mono_now = monotonic_clock_.now();

    Duration latency = Duration::from_nanoseconds(0);
    if (origin_timestamp.nanoseconds() > 0ULL && origin_timestamp.domain() == ts_now.domain()) {
        const Duration diff = ts_now.elapsed_since(origin_timestamp);
        if (diff.nanoseconds() >= 0) {
            latency = diff;
        }
    } else if (origin_timestamp.nanoseconds() > 0ULL &&
               origin_timestamp.domain() == mono_now.domain()) {
        const Duration diff = mono_now.elapsed_since(origin_timestamp);
        if (diff.nanoseconds() >= 0) {
            latency = diff;
        }
    }

    ClockSyncStatus sync_st = primary_clock_.sync_status();
    double eff_conf = std::clamp(std::isfinite(confidence) ? confidence : 0.0, 0.0, 1.0);
    if (synchronizer_ != nullptr) {
        const ClockSyncReport rep = synchronizer_->report();
        sync_st = rep.status;
        if (rep.sample_count > 0U) {
            eff_conf = std::min(eff_conf, rep.sync_confidence);
        }
    }

    return TimeSyncMetadata{ts_now,
                            primary_clock_.clock_id(),
                            primary_clock_.kind(),
                            mono_now,
                            source,
                            sequence_number,
                            latency,
                            eff_conf,
                            sync_st};
}

} // namespace firevision::time
