#ifndef FIREVISION_SENSORS_FIRE_PREDICTION_ENGINE_HPP
#define FIREVISION_SENSORS_FIRE_PREDICTION_ENGINE_HPP

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/sensors/fire_prediction_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

class FireBehaviourPredictor;

class ScopedFirePredictionSink final {
public:
    ScopedFirePredictionSink() noexcept = default;
    ScopedFirePredictionSink(FireBehaviourPredictor* predictor, std::uint64_t sink_id) noexcept;
    ~ScopedFirePredictionSink();

    ScopedFirePredictionSink(const ScopedFirePredictionSink&) = delete;
    ScopedFirePredictionSink& operator=(const ScopedFirePredictionSink&) = delete;
    ScopedFirePredictionSink(ScopedFirePredictionSink&& other) noexcept;
    ScopedFirePredictionSink& operator=(ScopedFirePredictionSink&& other) noexcept;

    [[nodiscard]] std::uint64_t id() const noexcept { return id_; }
    [[nodiscard]] bool is_active() const noexcept;
    void unregister() noexcept;

private:
    FireBehaviourPredictor* predictor_{nullptr};
    std::uint64_t id_{0U};
};

// Multi-horizon deterministic fire, heat, and smoke spread predictor (10s, 30s, 1m, 5m).
class FireBehaviourPredictor final {
public:
    explicit FireBehaviourPredictor(FirePredictionConfig config = FirePredictionConfig{},
                                    std::string instance_id = "fire-behaviour-predictor",
                                    const time::TimeProvider* time_provider = nullptr);
    ~FireBehaviourPredictor();

    FireBehaviourPredictor(const FireBehaviourPredictor&) = delete;
    FireBehaviourPredictor& operator=(const FireBehaviourPredictor&) = delete;
    FireBehaviourPredictor(FireBehaviourPredictor&&) = delete;
    FireBehaviourPredictor& operator=(FireBehaviourPredictor&&) = delete;

    [[nodiscard]] core::Result<FirePredictionResult> predict(
        const FirePredictionInput& input) const;
    [[nodiscard]] core::Result<FirePredictionResult> predict_and_notify(
        const FirePredictionInput& input);

    [[nodiscard]] std::uint64_t register_sink(IFirePredictionSink* sink);
    [[nodiscard]] ScopedFirePredictionSink register_sink_scoped(IFirePredictionSink* sink);
    [[nodiscard]] ScopedFirePredictionSink register_sink_fn(
        std::string name,
        std::function<core::Status(const FirePredictionResult&)> callback);
    void unregister_sink(std::uint64_t sink_id) noexcept;

    void set_config(FirePredictionConfig config);
    [[nodiscard]] FirePredictionConfig config() const;
    [[nodiscard]] FirePredictionMetrics metrics() const noexcept;
    [[nodiscard]] std::optional<FirePredictionResult> last_result() const;

private:
    struct SinkEntry {
        std::uint64_t id{0U};
        IFirePredictionSink* external_sink{nullptr};
        std::shared_ptr<IFirePredictionSink> owned_sink{};
        bool active{true};
    };

    [[nodiscard]] time::Timestamp current_timestamp() const noexcept;
    void notify_sinks(const FirePredictionResult& result);
    void record_latency(std::uint64_t ns, std::size_t rooms) const noexcept;

    FirePredictionConfig config_;
    std::string instance_id_;
    time::DefaultTimeProvider default_time_{};
    const time::TimeProvider* time_provider_;

    mutable std::mutex mutex_{};
    std::optional<FirePredictionResult> last_result_{};

    mutable std::mutex sink_mutex_{};
    std::vector<SinkEntry> sinks_{};

    std::atomic<std::uint64_t> next_sink_id_{1U};
    mutable std::atomic<std::uint64_t> next_seq_{1U};
    mutable std::atomic<std::uint64_t> predictions_computed_{0U};
    mutable std::atomic<std::uint64_t> total_rooms_simulated_{0U};
    std::atomic<std::uint64_t> sinks_notified_{0U};

    mutable std::mutex latency_mutex_{};
    mutable std::uint64_t min_latency_ns_{0U};
    mutable std::uint64_t max_latency_ns_{0U};
    mutable std::uint64_t total_latency_ns_{0U};
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_FIRE_PREDICTION_ENGINE_HPP
