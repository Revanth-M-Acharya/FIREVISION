#ifndef FIREVISION_DIGITAL_TWIN_BLACKBOX_REPLAY_CONTROLLER_HPP
#define FIREVISION_DIGITAL_TWIN_BLACKBOX_REPLAY_CONTROLLER_HPP

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/blackbox/replay_player.hpp"
#include "firevision/digital_twin/dashboard/dashboard_model.hpp"
#include "firevision/time/time_sync.hpp"

namespace firevision::digital_twin {

enum class ReplayPlaybackState : std::uint8_t {
    Idle = 0U,
    Paused = 1U,
    Playing = 2U,
    FastForward = 3U,
    SlowMotion = 4U,
    Reverse = 5U
};

[[nodiscard]] constexpr const char* to_string(ReplayPlaybackState st) noexcept {
    switch (st) {
        case ReplayPlaybackState::Idle: return "Idle";
        case ReplayPlaybackState::Paused: return "Paused";
        case ReplayPlaybackState::Playing: return "Playing";
        case ReplayPlaybackState::FastForward: return "FastForward";
        case ReplayPlaybackState::SlowMotion: return "SlowMotion";
        case ReplayPlaybackState::Reverse: return "Reverse";
    }
    return "Idle";
}

// Strictly Read-Only Blackbox Playback Controller integrating time::ReplayClock and DashboardModel (Phase 4.9).
class ReplayController final {
public:
    static constexpr bool is_read_only() noexcept { return true; }

    explicit ReplayController(ReplayPlayer& player,
                              DashboardModel* dashboard = nullptr);
    ~ReplayController() = default;

    ReplayController(const ReplayController&) = delete;
    ReplayController& operator=(const ReplayController&) = delete;

    [[nodiscard]] core::Status play(double rate = 1.0);
    void pause();
    [[nodiscard]] core::Result<ReplayFrameResult> seek(std::uint64_t timestamp_ns);
    void set_rate(double rate);
    [[nodiscard]] core::Result<ReplayFrameResult> step_forward();
    [[nodiscard]] core::Result<ReplayFrameResult> step_backward();
    [[nodiscard]] core::Result<ReplayFrameResult> jump_to_bookmark(std::uint64_t bookmark_id);
    [[nodiscard]] core::Result<ReplayFrameResult> tick(double wall_dt_seconds);

    [[nodiscard]] ReplayPlaybackState state() const noexcept;
    [[nodiscard]] double playback_rate() const noexcept;
    [[nodiscard]] std::uint64_t current_timestamp_ns() const noexcept;
    [[nodiscard]] std::size_t current_index() const noexcept;
    [[nodiscard]] std::optional<RenderSnapshot> current_snapshot() const;

private:
    void sync_dashboard_locked(const ReplayFrameResult& frame);

    ReplayPlayer& player_;
    DashboardModel* dashboard_{nullptr};
    mutable std::mutex mutex_{};
    time::ReplayClock clock_{"blackbox-replay-clock", 0ULL, 1.0, time::ClockDomain::System};
    ReplayPlaybackState state_{ReplayPlaybackState::Idle};
    double rate_{1.0};
    std::uint64_t current_ts_ns_{0U};
    std::size_t current_idx_{0U};
    std::optional<RenderSnapshot> current_snapshot_{};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_BLACKBOX_REPLAY_CONTROLLER_HPP
