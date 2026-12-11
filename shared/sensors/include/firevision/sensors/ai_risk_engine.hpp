#ifndef FIREVISION_SENSORS_AI_RISK_ENGINE_HPP
#define FIREVISION_SENSORS_AI_RISK_ENGINE_HPP

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/sensors/ai_risk_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

class AiRiskAssessmentEngine;

class ScopedAiRiskSink final {
public:
    ScopedAiRiskSink() noexcept = default;
    ScopedAiRiskSink(AiRiskAssessmentEngine* engine, std::uint64_t sink_id) noexcept;
    ~ScopedAiRiskSink();

    ScopedAiRiskSink(const ScopedAiRiskSink&) = delete;
    ScopedAiRiskSink& operator=(const ScopedAiRiskSink&) = delete;
    ScopedAiRiskSink(ScopedAiRiskSink&& other) noexcept;
    ScopedAiRiskSink& operator=(ScopedAiRiskSink&& other) noexcept;

    [[nodiscard]] std::uint64_t id() const noexcept { return id_; }
    [[nodiscard]] bool is_active() const noexcept;
    void unregister() noexcept;

private:
    AiRiskAssessmentEngine* engine_{nullptr};
    std::uint64_t id_{0U};
};

// Infers severity, priority, threat level, medical risk, resource allocation & commands.
class AiRiskAssessmentEngine final : public IHazardEngineSink,
                                       public IFirePredictionSink,
                                       public IOccupancyIntelligenceSink,
                                       public IFusionOutputSink {
public:
    explicit AiRiskAssessmentEngine(AiRiskEngineConfig config = AiRiskEngineConfig{},
                                    std::string instance_id = "ai-risk-engine",
                                    const time::TimeProvider* time_provider = nullptr);
    ~AiRiskAssessmentEngine() override;

    AiRiskAssessmentEngine(const AiRiskAssessmentEngine&) = delete;
    AiRiskAssessmentEngine& operator=(const AiRiskAssessmentEngine&) = delete;
    AiRiskAssessmentEngine(AiRiskAssessmentEngine&&) = delete;
    AiRiskAssessmentEngine& operator=(AiRiskAssessmentEngine&&) = delete;

    // Upstream intelligence observers
    [[nodiscard]] std::string sink_name() const override { return instance_id_; }
    [[nodiscard]] core::Status on_hazard_updated(const BuildingHazardSnapshot& snapshot) override;
    [[nodiscard]] core::Status on_fire_prediction_updated(
        const FirePredictionResult& result) override;
    [[nodiscard]] core::Status on_occupancy_updated(
        const OccupancyIntelligenceSnapshot& snapshot) override;
    [[nodiscard]] core::Status on_fusion_updated(const FusionZoneSummary& summary) override;

    // Explicit risk assessment evaluation
    [[nodiscard]] core::Result<BuildingRiskAssessment> assess(
        const BuildingHazardSnapshot& hazard_snapshot,
        const std::optional<FirePredictionResult>& fire_prediction = std::nullopt,
        const std::optional<OccupancyIntelligenceSnapshot>& occupancy = std::nullopt,
        const std::optional<AvailableResourcePool>& pool_override = std::nullopt);

    [[nodiscard]] std::optional<BuildingRiskAssessment> latest_assessment() const;

    [[nodiscard]] std::uint64_t register_sink(IAiRiskAssessmentSink* sink);
    [[nodiscard]] ScopedAiRiskSink register_sink_scoped(IAiRiskAssessmentSink* sink);
    [[nodiscard]] ScopedAiRiskSink register_sink_fn(
        std::string name,
        std::function<core::Status(const BuildingRiskAssessment&)> callback);
    void unregister_sink(std::uint64_t sink_id) noexcept;

    void set_config(AiRiskEngineConfig config);
    [[nodiscard]] AiRiskEngineConfig config() const;
    [[nodiscard]] AiRiskEngineMetrics metrics() const noexcept;

private:
    struct SinkEntry {
        std::uint64_t id{0U};
        IAiRiskAssessmentSink* external_sink{nullptr};
        std::shared_ptr<IAiRiskAssessmentSink> owned_sink{};
        bool active{true};
    };

    [[nodiscard]] time::Timestamp current_timestamp() const noexcept;
    void notify_sinks(const BuildingRiskAssessment& assessment);
    void record_latency(std::uint64_t ns,
                        std::size_t rooms,
                        std::size_t cmds,
                        std::size_t shortfalls) noexcept;

    AiRiskEngineConfig config_;
    std::string instance_id_;
    time::DefaultTimeProvider default_time_{};
    const time::TimeProvider* time_provider_;

    mutable std::mutex mutex_{};
    std::optional<FirePredictionResult> cached_prediction_{};
    std::optional<OccupancyIntelligenceSnapshot> cached_occupancy_{};
    std::vector<FusionZoneSummary> cached_fusion_{};
    std::optional<BuildingRiskAssessment> latest_assessment_{};

    mutable std::mutex sink_mutex_{};
    std::vector<SinkEntry> sinks_{};

    std::atomic<std::uint64_t> next_sink_id_{1U};
    std::atomic<std::uint64_t> next_seq_{1U};
    std::atomic<std::uint64_t> next_alloc_id_{1U};
    std::atomic<std::uint64_t> next_cmd_id_{1U};

    std::atomic<std::uint64_t> assessments_computed_{0U};
    std::atomic<std::uint64_t> room_risks_inferred_{0U};
    std::atomic<std::uint64_t> commands_generated_{0U};
    std::atomic<std::uint64_t> mutual_aid_shortfalls_{0U};
    std::atomic<std::uint64_t> sinks_notified_{0U};

    mutable std::mutex latency_mutex_{};
    std::uint64_t min_latency_ns_{0U};
    std::uint64_t max_latency_ns_{0U};
    std::uint64_t total_latency_ns_{0U};
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_AI_RISK_ENGINE_HPP
