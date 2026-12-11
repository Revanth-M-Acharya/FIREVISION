#ifndef FIREVISION_SENSORS_SENSOR_FUSION_ENGINE_HPP
#define FIREVISION_SENSORS_SENSOR_FUSION_ENGINE_HPP

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/sensors/sensor_event_types.hpp"
#include "firevision/sensors/sensor_fusion_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

class SensorFusionEngine;

class ScopedFusionSink final {
public:
    ScopedFusionSink() noexcept = default;
    ScopedFusionSink(SensorFusionEngine* engine, std::uint64_t sink_id) noexcept;
    ~ScopedFusionSink();

    ScopedFusionSink(const ScopedFusionSink&) = delete;
    ScopedFusionSink& operator=(const ScopedFusionSink&) = delete;
    ScopedFusionSink(ScopedFusionSink&& other) noexcept;
    ScopedFusionSink& operator=(ScopedFusionSink&& other) noexcept;

    [[nodiscard]] std::uint64_t id() const noexcept { return id_; }
    [[nodiscard]] bool is_active() const noexcept;
    void unregister() noexcept;

private:
    SensorFusionEngine* engine_{nullptr};
    std::uint64_t id_{0U};
};

// Stateless utility normalizing all 25 UniversalSensorType modalities into [0, 1] activation.
class SensorEvidenceNormalizer final {
public:
    [[nodiscard]] static double normalize_activation(const SensorEvidenceObservation& obs) noexcept;
    [[nodiscard]] static double sensor_reliability(
        const SensorEvidenceObservation& obs,
        const time::Timestamp& now,
        const FusionEngineConfig& cfg) noexcept;
    [[nodiscard]] static std::vector<UniversalSensorType> expected_modalities_for(
        FusionHypothesisKind hypothesis);
};

// Multi-sensor Bayesian / Dempster-Shafer fusion engine implementing ISensorBusSubscriber.
class SensorFusionEngine final : public ISensorBusSubscriber {
public:
    explicit SensorFusionEngine(FusionEngineConfig config = FusionEngineConfig{},
                                std::string instance_id = "sensor-fusion-engine",
                                const time::TimeProvider* time_provider = nullptr);
    ~SensorFusionEngine() override;

    SensorFusionEngine(const SensorFusionEngine&) = delete;
    SensorFusionEngine& operator=(const SensorFusionEngine&) = delete;
    SensorFusionEngine(SensorFusionEngine&&) = delete;
    SensorFusionEngine& operator=(SensorFusionEngine&&) = delete;

    // ISensorBusSubscriber entrypoint (SensorEventBus -> SensorFusionEngine -> IFusionOutputSink)
    [[nodiscard]] std::string subscriber_name() const override { return instance_id_; }
    [[nodiscard]] DeliveryAck on_sensor_event(const SensorEvent& event) override;

    // Direct / synchronous ingestion APIs
    [[nodiscard]] core::Result<FusionZoneSummary> ingest_sensor_event(const SensorEvent& event);
    [[nodiscard]] core::Result<FusionZoneSummary> ingest_descriptor_and_sample(
        const UniversalSensorDescriptor& descriptor,
        const SensorSample& sample);
    void update_sensor_health(domain::ids::SensorId sensor_id,
                              SensorHealth health,
                              const time::Timestamp& now);
    bool remove_sensor(domain::ids::SensorId sensor_id);
    std::size_t prune_stale(const time::Timestamp& now);

    // Deterministic fusion evaluation & queries
    [[nodiscard]] core::Result<FusionZoneSummary> evaluate_scope(
        const FusionScopeKey& scope,
        const time::Timestamp& now) const;
    [[nodiscard]] std::optional<FusionZoneSummary> latest_summary(
        const FusionScopeKey& scope) const;
    [[nodiscard]] std::vector<FusionZoneSummary> all_summaries() const;
    [[nodiscard]] std::vector<SensorEvidenceObservation> scope_observations(
        const FusionScopeKey& scope) const;

    // Output sink registration (e.g., BsmFusionSink for Digital Twin updates)
    [[nodiscard]] std::uint64_t register_sink(IFusionOutputSink* sink);
    [[nodiscard]] ScopedFusionSink register_sink_scoped(IFusionOutputSink* sink);
    [[nodiscard]] ScopedFusionSink register_sink_fn(
        std::string name,
        std::function<core::Status(const FusionZoneSummary&)> callback);
    void unregister_sink(std::uint64_t sink_id) noexcept;

    void set_config(FusionEngineConfig config);
    [[nodiscard]] FusionEngineConfig config() const;
    [[nodiscard]] FusionEngineMetrics metrics() const noexcept;

private:
    struct SinkEntry {
        std::uint64_t id{0U};
        IFusionOutputSink* external_sink{nullptr};
        std::shared_ptr<IFusionOutputSink> owned_sink{};
        bool active{true};
    };

    struct ScopeBucket {
        std::map<domain::ids::SensorId, SensorEvidenceObservation> observations{};
        bool had_prior_elevated_hazard{false};
        time::Timestamp last_elevated_at{};
        std::optional<FusionZoneSummary> latest{};
    };

    [[nodiscard]] time::Timestamp current_timestamp() const noexcept;
    [[nodiscard]] static FusionScopeKey make_scope_key(
        const SensorBuildingMapping& mapping) noexcept;
    [[nodiscard]] FusionZoneSummary compute_summary_locked(
        const FusionScopeKey& scope,
        const ScopeBucket& bucket,
        const time::Timestamp& now) const;
    [[nodiscard]] FusedAssessment compute_hypothesis_locked(
        FusionHypothesisKind hypothesis,
        const FusionScopeKey& scope,
        const ScopeBucket& bucket,
        const time::Timestamp& now) const;
    void notify_sinks(const FusionZoneSummary& summary);
    void record_latency(std::uint64_t ns) noexcept;

    FusionEngineConfig config_;
    std::string instance_id_;
    time::DefaultTimeProvider default_time_{};
    const time::TimeProvider* time_provider_;

    mutable std::mutex mutex_{};
    std::map<FusionScopeKey, ScopeBucket> scopes_{};
    std::map<domain::ids::SensorId, FusionScopeKey> sensor_to_scope_{};

    mutable std::mutex sink_mutex_{};
    std::vector<SinkEntry> sinks_{};

    std::atomic<std::uint64_t> next_sink_id_{1U};
    mutable std::atomic<std::uint64_t> next_assessment_id_{1U};
    mutable std::atomic<std::uint64_t> next_summary_seq_{1U};

    std::atomic<std::uint64_t> events_ingested_{0U};
    mutable std::atomic<std::uint64_t> assessments_computed_{0U};
    std::atomic<std::uint64_t> sinks_notified_{0U};
    mutable std::atomic<std::uint64_t> conflicts_detected_{0U};
    mutable std::atomic<std::uint64_t> outliers_downweighted_{0U};
    mutable std::atomic<std::uint64_t> false_alarms_flagged_{0U};
    mutable std::atomic<std::uint64_t> degraded_assessments_{0U};
    std::atomic<std::uint64_t> stale_sensors_pruned_{0U};

    mutable std::mutex latency_mutex_{};
    std::uint64_t min_latency_ns_{0U};
    std::uint64_t max_latency_ns_{0U};
    std::uint64_t total_latency_ns_{0U};
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_FUSION_ENGINE_HPP
