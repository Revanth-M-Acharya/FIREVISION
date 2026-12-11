#include "firevision/digital_twin/blackbox/replay_controller.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace firevision::digital_twin {

ReplayController::ReplayController(ReplayPlayer& player, DashboardModel* dashboard)
    : player_(player), dashboard_(dashboard) {
    if (player_.is_loaded() && player_.record_count() > 0U) {
        current_ts_ns_ = player_.start_timestamp_ns();
        clock_.seek(time::Timestamp{current_ts_ns_, time::ClockDomain::System});
        clock_.pause();
        state_ = ReplayPlaybackState::Paused;
        auto res = player_.frame_at_index(0U);
        if (res.ok()) {
            current_snapshot_ = res.value().snapshot;
        }
    }
}

void ReplayController::sync_dashboard_locked(const ReplayFrameResult& frame) {
    if (dashboard_ == nullptr) {
        return;
    }
    dashboard_->set_replay_mode(true);
    dashboard_->set_page(DashboardPage::BlackBox);
    DashboardStateInputs inp;
    inp.render_snapshot = frame.snapshot;
    TimelineEntryVm te;
    te.event_id = frame.sequence;
    te.timestamp = time::Timestamp{frame.timestamp_ns, time::ClockDomain::System};
    te.category = to_string(frame.kind);
    te.description = frame.summary;
    inp.timeline_events.push_back(std::move(te));
    dashboard_->update_from_state(
        inp, time::Timestamp{frame.timestamp_ns, time::ClockDomain::System});
}

core::Status ReplayController::play(double rate) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!player_.is_loaded() || player_.record_count() == 0U) {
        return core::Status::failure(core::ErrorCode::NotFound,
                                     "Cannot start replay without loaded FVBB journal");
    }
    if (current_ts_ns_ < player_.start_timestamp_ns() ||
        current_ts_ns_ > player_.end_timestamp_ns()) {
        current_ts_ns_ = player_.start_timestamp_ns();
    }
    rate_ = (std::fabs(rate) < 0.05) ? 1.0 : std::clamp(rate, -8.0, 8.0);
    clock_.set_playback_rate(std::fabs(rate_));
    clock_.resume();
    if (rate_ < 0.0) {
        state_ = ReplayPlaybackState::Reverse;
    } else if (rate_ > 1.1) {
        state_ = ReplayPlaybackState::FastForward;
    } else if (rate_ < 0.9) {
        state_ = ReplayPlaybackState::SlowMotion;
    } else {
        state_ = ReplayPlaybackState::Playing;
    }
    if (dashboard_ != nullptr) {
        dashboard_->set_replay_mode(true);
        dashboard_->set_page(DashboardPage::BlackBox);
    }
    return core::Status::success();
}

void ReplayController::pause() {
    std::lock_guard<std::mutex> lock(mutex_);
    clock_.pause();
    if (player_.is_loaded()) {
        state_ = ReplayPlaybackState::Paused;
    }
}

void ReplayController::set_rate(double rate) {
    std::lock_guard<std::mutex> lock(mutex_);
    rate_ = (std::fabs(rate) < 0.05) ? 1.0 : std::clamp(rate, -8.0, 8.0);
    clock_.set_playback_rate(std::fabs(rate_));
    if (state_ != ReplayPlaybackState::Paused && state_ != ReplayPlaybackState::Idle) {
        if (rate_ < 0.0) {
            state_ = ReplayPlaybackState::Reverse;
        } else if (rate_ > 1.1) {
            state_ = ReplayPlaybackState::FastForward;
        } else if (rate_ < 0.9) {
            state_ = ReplayPlaybackState::SlowMotion;
        } else {
            state_ = ReplayPlaybackState::Playing;
        }
    }
}

core::Result<ReplayFrameResult> ReplayController::seek(std::uint64_t timestamp_ns) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!player_.is_loaded() || player_.record_count() == 0U) {
        return core::Status::failure(
            core::ErrorCode::NotFound, "No loaded Blackbox journal");
    }
    const std::uint64_t clamped_ts =
        std::clamp(timestamp_ns, player_.start_timestamp_ns(), player_.end_timestamp_ns());
    auto res = player_.frame_at(clamped_ts);
    if (!res.ok()) {
        return res;
    }
    current_idx_ = res.value().record_index;
    current_ts_ns_ = clamped_ts;
    current_snapshot_ = res.value().snapshot;
    clock_.seek(time::Timestamp{clamped_ts, time::ClockDomain::System});
    if (state_ == ReplayPlaybackState::Idle) {
        state_ = ReplayPlaybackState::Paused;
    }
    sync_dashboard_locked(res.value());
    return res;
}

core::Result<ReplayFrameResult> ReplayController::step_forward() {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::size_t total = player_.record_count();
    if (!player_.is_loaded() || total == 0U) {
        return core::Status::failure(
            core::ErrorCode::NotFound, "No loaded Blackbox journal");
    }
    const std::size_t next_idx = std::min(total - 1U, current_idx_ + 1U);
    auto res = player_.frame_at_index(next_idx);
    if (!res.ok()) {
        return res;
    }
    current_idx_ = res.value().record_index;
    current_ts_ns_ = res.value().timestamp_ns;
    current_snapshot_ = res.value().snapshot;
    clock_.seek(time::Timestamp{current_ts_ns_, time::ClockDomain::System});
    state_ = ReplayPlaybackState::Paused;
    clock_.pause();
    sync_dashboard_locked(res.value());
    return res;
}

core::Result<ReplayFrameResult> ReplayController::step_backward() {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::size_t total = player_.record_count();
    if (!player_.is_loaded() || total == 0U) {
        return core::Status::failure(
            core::ErrorCode::NotFound, "No loaded Blackbox journal");
    }
    const std::size_t prev_idx = (current_idx_ > 0U) ? (current_idx_ - 1U) : 0U;
    auto res = player_.frame_at_index(prev_idx);
    if (!res.ok()) {
        return res;
    }
    current_idx_ = res.value().record_index;
    current_ts_ns_ = res.value().timestamp_ns;
    current_snapshot_ = res.value().snapshot;
    clock_.seek(time::Timestamp{current_ts_ns_, time::ClockDomain::System});
    state_ = ReplayPlaybackState::Paused;
    clock_.pause();
    sync_dashboard_locked(res.value());
    return res;
}

core::Result<ReplayFrameResult> ReplayController::jump_to_bookmark(std::uint64_t bookmark_id) {
    const auto bms = player_.bookmarks();
    for (const auto& bm : bms) {
        if (bm.bookmark_id == bookmark_id) {
            return seek(bm.timestamp_ns);
        }
    }
    return core::Status::failure(
        core::ErrorCode::NotFound, "Requested Blackbox bookmark not found");
}

core::Result<ReplayFrameResult> ReplayController::tick(double wall_dt_seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!player_.is_loaded() || player_.record_count() == 0U) {
        return core::Status::failure(
            core::ErrorCode::NotFound, "No loaded Blackbox journal");
    }
    if (state_ == ReplayPlaybackState::Paused || state_ == ReplayPlaybackState::Idle) {
        return player_.frame_at_index(current_idx_);
    }

    const double clamped_dt = std::clamp(wall_dt_seconds, 0.0, 5.0);
    const std::int64_t signed_delta_ns =
        static_cast<std::int64_t>(std::llround(clamped_dt * 1e9 * rate_));

    std::uint64_t next_ts{0U};
    const std::uint64_t min_ts = player_.start_timestamp_ns();
    const std::uint64_t max_ts = player_.end_timestamp_ns();

    if (signed_delta_ns >= 0) {
        const std::uint64_t add = static_cast<std::uint64_t>(signed_delta_ns);
        next_ts = (current_ts_ns_ + add >= max_ts) ? max_ts : (current_ts_ns_ + add);
        if (next_ts >= max_ts) {
            state_ = ReplayPlaybackState::Paused;
            clock_.pause();
        }
    } else {
        const std::uint64_t sub = static_cast<std::uint64_t>(-signed_delta_ns);
        next_ts = (current_ts_ns_ <= min_ts + sub) ? min_ts : (current_ts_ns_ - sub);
        if (next_ts <= min_ts) {
            state_ = ReplayPlaybackState::Paused;
            clock_.pause();
        }
    }

    auto res = player_.frame_at(next_ts);
    if (!res.ok()) {
        return res;
    }
    current_idx_ = res.value().record_index;
    current_ts_ns_ = next_ts;
    current_snapshot_ = res.value().snapshot;
    clock_.seek(time::Timestamp{next_ts, time::ClockDomain::System});
    sync_dashboard_locked(res.value());
    return res;
}

ReplayPlaybackState ReplayController::state() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

double ReplayController::playback_rate() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return rate_;
}

std::uint64_t ReplayController::current_timestamp_ns() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_ts_ns_;
}

std::size_t ReplayController::current_index() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_idx_;
}

std::optional<RenderSnapshot> ReplayController::current_snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_snapshot_;
}

} // namespace firevision::digital_twin
