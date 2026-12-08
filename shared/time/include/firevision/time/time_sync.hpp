#ifndef FIREVISION_TIME_TIME_SYNC_HPP
#define FIREVISION_TIME_TIME_SYNC_HPP

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "firevision/time/time.hpp"

namespace firevision::time {

/**
 * @brief Identifies the backing clock source kind with zero hidden assumptions.
 */
enum class ClockKind : std::uint8_t {
    Simulation = 0U,
    Real = 1U,
    Replay = 2U,
    Qnx = 3U
};

[[nodiscard]] constexpr const char* to_string(ClockKind kind) noexcept {
    switch (kind) {
        case ClockKind::Simulation: return "Simulation";
        case ClockKind::Real: return "Real";
        case ClockKind::Replay: return "Replay";
        case ClockKind::Qnx: return "Qnx";
    }
    return "Real";
}

/**
 * @brief Explicit synchronization health of a clock source.
 */
enum class ClockSyncStatus : std::uint8_t {
    Unsynchronized = 0U,
    Synchronizing = 1U,
    Synchronized = 2U,
    Degraded = 3U,
    Holdover = 4U,
    Faulted = 5U
};

[[nodiscard]] constexpr const char* to_string(ClockSyncStatus status) noexcept {
    switch (status) {
        case ClockSyncStatus::Unsynchronized: return "Unsynchronized";
        case ClockSyncStatus::Synchronizing: return "Synchronizing";
        case ClockSyncStatus::Synchronized: return "Synchronized";
        case ClockSyncStatus::Degraded: return "Degraded";
        case ClockSyncStatus::Holdover: return "Holdover";
        case ClockSyncStatus::Faulted: return "Faulted";
    }
    return "Unsynchronized";
}

using ClockId = std::string;

/**
 * @brief Complete first-class timing and synchronization envelope carried by every state update.
 */
struct TimeSyncMetadata {
    Timestamp timestamp{};
    ClockId clock_id{};
    ClockKind clock_kind{ClockKind::Real};
    Timestamp monotonic_time{};
    std::string source{};
    std::uint64_t sequence_number{0U};
    Duration latency{};
    double confidence{0.0};
    ClockSyncStatus sync_status{ClockSyncStatus::Unsynchronized};

    [[nodiscard]] bool is_valid() const noexcept;

    [[nodiscard]] bool operator==(const TimeSyncMetadata& other) const noexcept {
        return timestamp == other.timestamp && clock_id == other.clock_id &&
               clock_kind == other.clock_kind && monotonic_time == other.monotonic_time &&
               source == other.source && sequence_number == other.sequence_number &&
               latency == other.latency && confidence == other.confidence &&
               sync_status == other.sync_status;
    }
};

/**
 * @brief Extended clock interface exposing Clock ID, kind, and synchronization status.
 */
class SynchronizedClock : public Clock {
public:
    ~SynchronizedClock() override = default;
    [[nodiscard]] virtual const ClockId& clock_id() const noexcept = 0;
    [[nodiscard]] virtual ClockKind kind() const noexcept = 0;
    [[nodiscard]] virtual ClockSyncStatus sync_status() const noexcept = 0;
};

/**
 * @brief Deterministic thread-safe simulation clock supporting explicit manual stepping.
 */
class SimulationClock final : public SynchronizedClock {
public:
    explicit SimulationClock(ClockId id = "sim-clock-0",
                             std::uint64_t initial_ns = 0ULL,
                             ClockDomain domain = ClockDomain::Steady,
                             ClockSyncStatus status = ClockSyncStatus::Synchronized);

    [[nodiscard]] Timestamp now() const noexcept override;
    [[nodiscard]] ClockDomain domain() const noexcept override { return domain_; }
    [[nodiscard]] const ClockId& clock_id() const noexcept override { return clock_id_; }
    [[nodiscard]] ClockKind kind() const noexcept override { return ClockKind::Simulation; }
    [[nodiscard]] ClockSyncStatus sync_status() const noexcept override;

    void set_time(Timestamp ts) noexcept;
    void advance_by(Duration delta) noexcept;
    void set_sync_status(ClockSyncStatus status) noexcept;

private:
    ClockId clock_id_;
    ClockDomain domain_;
    std::atomic<std::uint64_t> ns_{0U};
    std::atomic<ClockSyncStatus> sync_status_{ClockSyncStatus::Synchronized};
};

/**
 * @brief Real wall/monotonic host clock implementation with explicit sync status.
 */
class RealClock final : public SynchronizedClock {
public:
    explicit RealClock(ClockId id = "real-clock-0",
                       ClockDomain domain = ClockDomain::System,
                       ClockSyncStatus initial_status = ClockSyncStatus::Unsynchronized);

    [[nodiscard]] Timestamp now() const noexcept override;
    [[nodiscard]] ClockDomain domain() const noexcept override { return domain_; }
    [[nodiscard]] const ClockId& clock_id() const noexcept override { return clock_id_; }
    [[nodiscard]] ClockKind kind() const noexcept override { return ClockKind::Real; }
    [[nodiscard]] ClockSyncStatus sync_status() const noexcept override;

    void set_sync_status(ClockSyncStatus status) noexcept;

private:
    ClockId clock_id_;
    ClockDomain domain_;
    std::atomic<ClockSyncStatus> sync_status_{ClockSyncStatus::Unsynchronized};
};

/**
 * @brief Deterministic trace/log replay clock supporting seek, monotonic advance, rate, pause/resume.
 */
class ReplayClock final : public SynchronizedClock {
public:
    explicit ReplayClock(ClockId id = "replay-clock-0",
                         std::uint64_t start_ns = 0ULL,
                         double playback_rate = 1.0,
                         ClockDomain domain = ClockDomain::System);

    [[nodiscard]] Timestamp now() const noexcept override;
    [[nodiscard]] ClockDomain domain() const noexcept override { return domain_; }
    [[nodiscard]] const ClockId& clock_id() const noexcept override { return clock_id_; }
    [[nodiscard]] ClockKind kind() const noexcept override { return ClockKind::Replay; }
    [[nodiscard]] ClockSyncStatus sync_status() const noexcept override;

    void seek(Timestamp ts) noexcept;
    void advance_to(Timestamp ts) noexcept;
    void step_by(Duration recorded_delta) noexcept;
    void set_playback_rate(double rate) noexcept;
    void pause() noexcept;
    void resume() noexcept;
    [[nodiscard]] bool is_paused() const noexcept;
    [[nodiscard]] double playback_rate() const noexcept;
    void set_sync_status(ClockSyncStatus status) noexcept;

private:
    ClockId clock_id_;
    ClockDomain domain_;
    mutable std::mutex mutex_{};
    std::uint64_t current_ns_{0U};
    double playback_rate_{1.0};
    bool paused_{false};
    ClockSyncStatus sync_status_{ClockSyncStatus::Synchronized};
};

/**
 * @brief QNX Neutrino kernel clock abstraction (uses __QNXNTO__ clock_gettime on QNX SDP 8.0,
 *        with explicit non-QNX fallback indicator on non-QNX development hosts).
 */
class QnxClock final : public SynchronizedClock {
public:
    explicit QnxClock(ClockId id = "qnx-clock-monotonic",
                      ClockDomain domain = ClockDomain::Steady,
                      ClockSyncStatus initial_status = ClockSyncStatus::Unsynchronized);

    [[nodiscard]] Timestamp now() const noexcept override;
    [[nodiscard]] ClockDomain domain() const noexcept override { return domain_; }
    [[nodiscard]] const ClockId& clock_id() const noexcept override { return clock_id_; }
    [[nodiscard]] ClockKind kind() const noexcept override { return ClockKind::Qnx; }
    [[nodiscard]] ClockSyncStatus sync_status() const noexcept override;
    [[nodiscard]] static bool is_native_qnx_kernel_clock() noexcept;

    void set_sync_status(ClockSyncStatus status) noexcept;

private:
    ClockId clock_id_;
    ClockDomain domain_;
    std::atomic<ClockSyncStatus> sync_status_{ClockSyncStatus::Unsynchronized};
};

struct SyncObservation {
    Timestamp reference_time{};
    Timestamp local_time{};
    Duration round_trip_delay{};
};

struct ClockSyncReport {
    ClockSyncStatus status{ClockSyncStatus::Unsynchronized};
    std::int64_t estimated_offset_ns{0};
    Duration last_rtt{};
    Duration max_abs_error{};
    std::uint64_t sample_count{0U};
    double sync_confidence{0.0};
};

/**
 * @brief Estimates clock offset, jitter/error bounds, and synchronization state transitions
 *        without making hidden assumptions about step limits or clock health.
 */
class ClockSynchronizer final {
public:
    explicit ClockSynchronizer(
        Duration max_synchronized_offset = Duration::from_milliseconds(5),
        Duration fault_threshold = Duration::from_milliseconds(500));

    void record_sample(const SyncObservation& obs) noexcept;
    void mark_holdover() noexcept;
    void reset() noexcept;

    [[nodiscard]] ClockSyncReport report() const noexcept;
    [[nodiscard]] Timestamp adjust_to_reference(const Timestamp& local_ts) const noexcept;

private:
    Duration max_sync_offset_;
    Duration fault_threshold_;
    mutable std::mutex mutex_{};
    ClockSyncReport report_{};
};

/**
 * @brief TimeProvider combining a primary SynchronizedClock and a monotonic reference clock,
 *        stamping first-class TimeSyncMetadata on state updates.
 */
class SynchronizedTimeProvider final : public TimeProvider {
public:
    SynchronizedTimeProvider(const SynchronizedClock& primary_clock,
                             const SynchronizedClock& monotonic_clock,
                             const ClockSynchronizer* synchronizer = nullptr) noexcept;

    [[nodiscard]] const Clock& steady_clock() const noexcept override { return monotonic_clock_; }
    [[nodiscard]] const Clock& system_clock() const noexcept override { return primary_clock_; }

    [[nodiscard]] const SynchronizedClock& primary_sync_clock() const noexcept {
        return primary_clock_;
    }
    [[nodiscard]] const SynchronizedClock& monotonic_sync_clock() const noexcept {
        return monotonic_clock_;
    }

    [[nodiscard]] TimeSyncMetadata stamp_update(const std::string& source,
                                                std::uint64_t sequence_number,
                                                const Timestamp& origin_timestamp,
                                                double confidence) const;

private:
    const SynchronizedClock& primary_clock_;
    const SynchronizedClock& monotonic_clock_;
    const ClockSynchronizer* synchronizer_{nullptr};
};

} // namespace firevision::time

#endif // FIREVISION_TIME_TIME_SYNC_HPP
