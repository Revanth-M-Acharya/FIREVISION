#include "firevision/digital_twin/rendering/render_scheduler.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace firevision::digital_twin {

ScopedFrameSink::ScopedFrameSink(RenderScheduler* scheduler, std::uint64_t sink_id) noexcept
    : scheduler_(scheduler), id_(sink_id) {}

ScopedFrameSink::~ScopedFrameSink() {
    unregister();
}

ScopedFrameSink::ScopedFrameSink(ScopedFrameSink&& other) noexcept
    : scheduler_(other.scheduler_), id_(other.id_) {
    other.scheduler_ = nullptr;
    other.id_ = 0U;
}

ScopedFrameSink& ScopedFrameSink::operator=(ScopedFrameSink&& other) noexcept {
    if (this != &other) {
        unregister();
        scheduler_ = other.scheduler_;
        id_ = other.id_;
        other.scheduler_ = nullptr;
        other.id_ = 0U;
    }
    return *this;
}

bool ScopedFrameSink::is_active() const noexcept {
    return scheduler_ != nullptr && id_ != 0U;
}

void ScopedFrameSink::unregister() noexcept {
    if (scheduler_ != nullptr && id_ != 0U) {
        scheduler_->unregister_frame_sink(id_);
    }
    scheduler_ = nullptr;
    id_ = 0U;
}

RenderScheduler::RenderScheduler(BuildingRenderer& renderer,
                                 double target_fps,
                                 std::string scheduler_id)
    : renderer_(renderer),
      target_fps_(std::clamp(target_fps, 1.0, 240.0)),
      frame_budget_ns_(static_cast<std::uint64_t>(std::llround(1.0e9 / target_fps_))),
      id_(scheduler_id.empty() ? "dt-render-scheduler" : std::move(scheduler_id)) {}

RenderScheduler::~RenderScheduler() {
    stop();
}

core::Status RenderScheduler::start() {
    std::lock_guard<std::mutex> lock(ctrl_mutex_);
    if (running_) {
        return core::Status::success();
    }
    stop_requested_ = false;
    running_ = true;
    dirty_pending_ = true;
    worker_ = std::thread(&RenderScheduler::worker_loop, this);
    return core::Status::success();
}

void RenderScheduler::stop() {
    std::thread to_join;
    {
        std::lock_guard<std::mutex> lock(ctrl_mutex_);
        if (!running_ && !worker_.joinable()) {
            return;
        }
        stop_requested_ = true;
        running_ = false;
        cv_.notify_all();
        to_join = std::move(worker_);
    }
    if (to_join.joinable()) {
        to_join.join();
    }
}

bool RenderScheduler::is_running() const noexcept {
    std::lock_guard<std::mutex> lock(ctrl_mutex_);
    return running_;
}

void RenderScheduler::request_redraw() {
    bool was_pending = false;
    {
        std::lock_guard<std::mutex> lock(ctrl_mutex_);
        was_pending = dirty_pending_;
        dirty_pending_ = true;
        cv_.notify_one();
    }
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    ++metrics_.redraw_requests;
    if (was_pending) {
        ++metrics_.coalesced_requests;
    }
}

std::shared_ptr<const RenderSnapshot> RenderScheduler::step_once(double dt_seconds) {
    const auto t0 = std::chrono::steady_clock::now();
    auto snap = renderer_.render_frame(dt_seconds);
    const auto t1 = std::chrono::steady_clock::now();
    const std::uint64_t elapsed_ns = static_cast<std::uint64_t>(
        std::max<std::int64_t>(0, std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()));

    {
        std::lock_guard<std::mutex> mlock(metrics_mutex_);
        ++metrics_.frames_rendered;
        metrics_.last_frame_time_ns = elapsed_ns;
        metrics_.max_frame_time_ns = std::max(metrics_.max_frame_time_ns, elapsed_ns);
        metrics_.total_frame_time_ns += elapsed_ns;
        if (elapsed_ns > frame_budget_ns_) {
            ++metrics_.frame_overruns;
        }
    }

    notify_sinks(snap);
    return snap;
}

std::uint64_t RenderScheduler::register_frame_sink(
    std::string name,
    std::function<void(const std::shared_ptr<const RenderSnapshot>&)> callback) {
    if (!callback) {
        return 0U;
    }
    const std::uint64_t sid = next_sink_id_.fetch_add(1U, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(sink_mutex_);
        sinks_.push_back({sid, std::move(name), std::move(callback), true});
        std::lock_guard<std::mutex> mlock(metrics_mutex_);
        metrics_.active_sinks = sinks_.size();
    }
    return sid;
}

ScopedFrameSink RenderScheduler::register_frame_sink_scoped(
    std::string name,
    std::function<void(const std::shared_ptr<const RenderSnapshot>&)> callback) {
    return ScopedFrameSink(this, register_frame_sink(std::move(name), std::move(callback)));
}

void RenderScheduler::unregister_frame_sink(std::uint64_t sink_id) noexcept {
    std::lock_guard<std::mutex> lock(sink_mutex_);
    sinks_.erase(
        std::remove_if(sinks_.begin(), sinks_.end(),
                       [sink_id](const SinkEntry& e) { return e.id == sink_id; }),
        sinks_.end());
    std::lock_guard<std::mutex> mlock(metrics_mutex_);
    metrics_.active_sinks = sinks_.size();
}

void RenderScheduler::notify_sinks(const std::shared_ptr<const RenderSnapshot>& snap) {
    std::vector<SinkEntry> copy;
    {
        std::lock_guard<std::mutex> lock(sink_mutex_);
        copy = sinks_;
    }
    for (const auto& s : copy) {
        if (s.active && s.cb) {
            s.cb(snap);
        }
    }
}

void RenderScheduler::worker_loop() {
    const auto budget = std::chrono::nanoseconds(frame_budget_ns_);
    const double dt_s = 1.0 / target_fps_;
    while (true) {
        {
            std::unique_lock<std::mutex> lock(ctrl_mutex_);
            cv_.wait_for(lock, budget, [this]() {
                return stop_requested_ || dirty_pending_;
            });
            if (stop_requested_) {
                break;
            }
            if (!dirty_pending_) {
                continue;
            }
            dirty_pending_ = false;
        }
        (void)step_once(dt_s);
    }
}

RenderSchedulerMetrics RenderScheduler::metrics() const noexcept {
    std::lock_guard<std::mutex> lock(metrics_mutex_);
    return metrics_;
}

} // namespace firevision::digital_twin
