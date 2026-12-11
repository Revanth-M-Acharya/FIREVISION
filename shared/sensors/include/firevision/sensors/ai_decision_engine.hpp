#ifndef FIREVISION_SENSORS_AI_DECISION_ENGINE_HPP
#define FIREVISION_SENSORS_AI_DECISION_ENGINE_HPP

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
#include "firevision/sensors/ai_decision_types.hpp"
#include "firevision/sensors/ai_risk_types.hpp"
#include "firevision/sensors/fire_prediction_types.hpp"
#include "firevision/sensors/firefighter_twin_types.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

class AiDecisionEngine;

class ScopedAiDecisionSink final {
public:
    ScopedAiDecisionSink() noexcept = default;
    ScopedAiDecisionSink(AiDecisionEngine* engine, std::uint64_t sink_id) noexcept;
    ~ScopedAiDecisionSink();

    ScopedAiDecisionSink(const ScopedAiDecisionSink&) = delete;
    ScopedAiDecisionSink& operator=(const ScopedAiDecisionSink&) = delete;
    ScopedAiDecisionSink(ScopedAiDecisionSink&& other) noexcept;
    ScopedAiDecisionSink& operator=(ScopedAiDecisionSink&& other) noexcept;

    [[nodiscard]] std::uint64_t id() const noexcept { return id_; }
    [[nodiscard]] bool is_active() const noexcept;
    void unregister() noexcept;

private:
    AiDecisionEngine* engine_{nullptr};
    std::uint64_t id_{0U};
};

// AI Decision Engine (Phase 3.9): Best/Safe/Blocked routes, evacuation, isolation,
// resource allocation, dynamic replanning, and tactical firefighter mission assignment.
class AiDecisionEngine final : public IAiRiskAssessmentSink,
                               public IHazardEngineSink,
                               public IFirePredictionSink,
                               public IOccupancyIntelligenceSink,
                               public IFirefighterTwinSink {
public:
    explicit AiDecisionEngine(AiDecisionEngineConfig config = AiDecisionEngineConfig{},
                              std::string instance_id = "ai-decision-engine",
                              const time::TimeProvider* time_provider = nullptr);
    ~AiDecisionEngine() override;

    AiDecisionEngine(const AiDecisionEngine&) = delete;
    AiDecisionEngine& operator=(const AiDecisionEngine&) = delete;
    AiDecisionEngine(AiDecisionEngine&&) = delete;
    AiDecisionEngine& operator=(AiDecisionEngine&&) = delete;

    // Decision navigation topology management
    void clear_topology();
    void add_node(DecisionGraphNode node);
    void add_edge(DecisionGraphEdge edge);
    bool set_edge_blocked(std::uint64_t edge_id, bool blocked, std::string reason = {});
    [[nodiscard]] std::size_t node_count() const;
    [[nodiscard]] std::size_t edge_count() const;

    // Upstream Phase 3.4 - 3.8 intelligence sinks
    [[nodiscard]] std::string sink_name() const override { return instance_id_; }
    [[nodiscard]] core::Status on_risk_assessed(
        const BuildingRiskAssessment& assessment) override;
    [[nodiscard]] core::Status on_hazard_updated(
        const BuildingHazardSnapshot& snapshot) override;
    [[nodiscard]] core::Status on_fire_prediction_updated(
        const FirePredictionResult& result) override;
    [[nodiscard]] core::Status on_occupancy_updated(
        const OccupancyIntelligenceSnapshot& snapshot) override;
    [[nodiscard]] core::Status on_firefighter_twin_updated(
        const SquadDigitalTwinSnapshot& snapshot) override;

    // On-demand single route evaluation and full building plan recomputation
    [[nodiscard]] RouteRecommendation compute_route_from_room(
        domain::ids::RoomId source_room_id,
        RouteProfile profile = RouteProfile::SafestMinHazard,
        std::optional<domain::ids::RoomId> target_room_id = std::nullopt) const;

    [[nodiscard]] core::Result<BuildingDecisionPlan> compute_plan(
        domain::ids::BuildingId building_id = domain::ids::BuildingId{1U},
        bool force_replan_reason = false,
        ReplanTriggerReason explicit_reason = ReplanTriggerReason::ManualOverride);

    [[nodiscard]] std::optional<BuildingDecisionPlan> latest_plan() const;

    [[nodiscard]] std::uint64_t register_sink(IAiDecisionSink* sink);
    [[nodiscard]] ScopedAiDecisionSink register_sink_scoped(IAiDecisionSink* sink);
    [[nodiscard]] ScopedAiDecisionSink register_sink_fn(
        std::string name,
        std::function<core::Status(const BuildingDecisionPlan&)> callback);
    void unregister_sink(std::uint64_t sink_id) noexcept;

    void set_config(AiDecisionEngineConfig config);
    [[nodiscard]] AiDecisionEngineConfig config() const;
    [[nodiscard]] AiDecisionEngineMetrics metrics() const noexcept;

private:
    struct SinkEntry {
        std::uint64_t id{0U};
        IAiDecisionSink* external_sink{nullptr};
        std::shared_ptr<IAiDecisionSink> owned_sink{};
        bool active{true};
    };

    struct DirectedEdge {
        DecisionGraphEdge edge{};
        std::uint64_t from_node{0U};
        std::uint64_t to_node{0U};
    };

    [[nodiscard]] time::Timestamp current_timestamp() const noexcept;
    [[nodiscard]] core::Result<BuildingDecisionPlan> evaluate_locked(
        domain::ids::BuildingId building_id,
        bool force_replan,
        ReplanTriggerReason explicit_reason);
    [[nodiscard]] RouteRecommendation compute_route_locked(
        std::uint64_t source_node_id,
        RouteProfile profile,
        std::optional<std::uint64_t> target_node_id,
        std::uint64_t& next_route_seq) const;
    void notify_sinks(const BuildingDecisionPlan& plan);
    void record_metrics(std::uint64_t ns,
                        std::size_t routes,
                        std::size_t blocked,
                        std::size_t isolations,
                        std::size_t missions,
                        bool replanned) noexcept;

    AiDecisionEngineConfig config_{};
    std::string instance_id_;
    const time::TimeProvider* time_provider_{nullptr};
    time::SteadyClock fallback_clock_{};

    mutable std::mutex mutex_{};
    std::map<std::uint64_t, DecisionGraphNode> nodes_{};
    std::map<std::uint64_t, DecisionGraphEdge> edges_{};
    std::map<std::uint64_t, std::vector<DirectedEdge>> adj_{};
    std::map<domain::ids::RoomId, std::uint64_t> room_to_node_{};

    std::optional<BuildingRiskAssessment> latest_risk_{};
    std::optional<BuildingHazardSnapshot> latest_hazard_{};
    std::optional<FirePredictionResult> latest_fire_{};
    std::optional<OccupancyIntelligenceSnapshot> latest_occupancy_{};
    std::optional<SquadDigitalTwinSnapshot> latest_squad_{};
    std::optional<BuildingDecisionPlan> latest_plan_{};

    std::vector<ReplanEvent> replan_history_{};
    std::uint64_t next_plan_seq_{1U};
    std::uint64_t current_revision_{1U};
    std::uint64_t next_replan_seq_{1U};
    std::uint64_t next_route_seq_{1U};
    std::uint64_t next_directive_seq_{1U};
    std::uint64_t next_mission_seq_{1U};
    std::uint64_t next_sink_id_{1U};
    std::vector<SinkEntry> sinks_{};

    std::atomic<std::uint64_t> plans_generated_{0U};
    std::atomic<std::uint64_t> routes_computed_{0U};
    std::atomic<std::uint64_t> blocked_edges_detected_{0U};
    std::atomic<std::uint64_t> isolation_directives_issued_{0U};
    std::atomic<std::uint64_t> missions_assigned_{0U};
    std::atomic<std::uint64_t> replans_triggered_{0U};
    std::atomic<std::uint64_t> sinks_notified_{0U};
    std::atomic<std::uint64_t> min_latency_ns_{0U};
    std::atomic<std::uint64_t> max_latency_ns_{0U};
    std::atomic<std::uint64_t> total_latency_ns_{0U};
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_AI_DECISION_ENGINE_HPP
