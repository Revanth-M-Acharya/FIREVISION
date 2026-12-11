#ifndef FIREVISION_DIGITAL_TWIN_RENDERING_RENDER_SCHEDULER_HPP
#define FIREVISION_DIGITAL_TWIN_RENDERING_RENDER_SCHEDULER_HPP

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/rendering/building_renderer.hpp"
#include "firevision/digital_twin/rendering/render_snapshot.hpp"

namespace firevision::digital_twin {

class RenderScheduler;

class ScopedFrameSink final {
public:
    ScopedFrameSink() noexcept = default;
    ScopedFrameSink(RenderScheduler* scheduler, std::uint64_t sink_id) noexcept;
    ~ScopedFrameSink();

    ScopedFrameSink(const ScopedFrameSink&) = delete;
    ScopedFrameSink& operator=(const ScopedFrameSink&) = delete;
    ScopedFrameSink(ScopedFrameSink&& other) noexcept;
    ScopedFrameSink& operator=(ScopedFrameSink&& other) noexcept;

    [[nodiscard]] std::uint64_t id() const noexcept { return id_; }
    [[nodiscard]] bool is_active() const noexcept;
    void unregister() noexcept;

private:
    RenderScheduler* scheduler_{nullptr};
    std::uint64_t id_{0U};
};

struct RenderSchedulerMetrics {
    std::uint64_t frames_rendered{0U};
    std::uint64_t redraw_requests{0U};
    std::uint64_t coalesced_requests{0U};
    std::uint64_t frame_overruns{0U};
    std::uint64_t last_frame_time_ns{0U};
    std::uint64_t max_frame_time_ns{0U};
    std::uint64_t total_frame_time_ns{0U};
    std::size_t active_sinks{0U};

    [[nodiscard]] double average_frame_time_ms() const noexcept {
        if (frames_rendered == 0U) {
            return 0.0;
        }
        return (static_cast<double>(total_frame_time_ns) /
                static_cast<double>(frames_rendered)) /
               1.0e6;
    }
};

// Fixed-step 60 FPS Render Scheduler with dirty-flag coalescing, frame-drop telemetry & RAII thread join (Phase 4.10).
class RenderScheduler final {
public:
    static constexpr double kDefaultTargetFps = 60.0;

    explicit RenderScheduler(BuildingRenderer& renderer,
                             double target_fps = kDefaultTargetFps,
                             std::string scheduler_id = "dt-render-scheduler");
    ~RenderScheduler();

    RenderScheduler(const RenderScheduler&) = delete;
    RenderScheduler& operator=(const RenderScheduler&) = delete;

    [[nodiscard]] core::Status start();
    void stop();
    [[nodiscard]] bool is_running() const noexcept;

    void request_redraw();
    [[nodiscard]] std::shared_ptr<const RenderSnapshot> step_once(double dt_seconds = 0.0166667);

    [[nodiscard]] std::uint64_t register_frame_sink(
        std::string name,
        std::function<void(const std::shared_ptr<const RenderSnapshot>&)> callback);
    [[nodiscard]] ScopedFrameSink register_frame_sink_scoped(
        std::string name,
        std::function<void(const std::shared_ptr<const RenderSnapshot>&)> callback);
    void unregister_frame_sink(std::uint64_t sink_id) noexcept;

    [[nodiscard]] RenderSchedulerMetrics metrics() const noexcept;

private:
    struct SinkEntry {
        std::uint64_t id{0U};
        std::string name{};
        std::function<void(const std::shared_ptr<const RenderSnapshot>&)> cb{};
        bool active{true};
    };

    void worker_loop();
    void notify_sinks(const std::shared_ptr<const RenderSnapshot>& snap);

    BuildingRenderer& renderer_;
    double target_fps_;
    std::uint64_t frame_budget_ns_;
    std::string id_;

    mutable std::mutex ctrl_mutex_{};
    std::condition_variable cv_{};
    bool running_{false};
    bool stop_requested_{false};
    bool dirty_pending_{false};
    std::thread worker_{};

    mutable std::mutex sink_mutex_{};
    std::vector<SinkEntry> sinks_{};
    std::atomic<std::uint64_t> next_sink_id_{1U};

    mutable std::mutex metrics_mutex_{};
    RenderSchedulerMetrics metrics_{};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_RENDERING_RENDER_SCHEDULER_HPP
