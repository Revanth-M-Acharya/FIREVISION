#ifndef FIREVISION_DIGITAL_TWIN_VISUALIZERS_DECISION_RENDERER_HPP
#define FIREVISION_DIGITAL_TWIN_VISUALIZERS_DECISION_RENDERER_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/sensors/ai_decision_types.hpp"
#include "firevision/sensors/ai_risk_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::digital_twin {

struct DecisionNodeVisualAnchor {
    std::uint64_t node_id{0U};
    std::uint64_t room_id{0U};
    std::uint64_t floor_id{0U};
    geometry::Point3D position{};
    sensors::DecisionNodeKind kind{sensors::DecisionNodeKind::Room};
    bool is_exit{false};
};

struct RouteRibbonVisual {
    std::uint64_t route_id{0U};
    std::uint64_t source_room_id{0U};
    sensors::RouteProfile profile{sensors::RouteProfile::SafestMinHazard};
    sensors::RouteEvaluationStatus status{sensors::RouteEvaluationStatus::OptimalSafe};
    bool passable{true};
    bool is_replan_diff{false};
    double total_distance_m{0.0};
    double estimated_travel_time_s{0.0};
    double max_segment_hazard{0.0};
    ColorRgba color{palette::kEscapeGreen};
};

struct BlockedSegmentVisual {
    std::uint64_t edge_id{0U};
    std::uint64_t from_room_id{0U};
    std::uint64_t to_room_id{0U};
    sensors::RouteBlockCause cause{sensors::RouteBlockCause::None};
    double hazard_score{0.0};
    ColorRgba color{palette::kDanger};
};

struct IsolationActuatorVisual {
    std::uint64_t directive_id{0U};
    sensors::IsolationActuatorKind actuator_kind{sensors::IsolationActuatorKind::FireDoor};
    std::uint64_t target_room_id{0U};
    std::uint64_t target_infra_id{0U};
    bool isolate_now{true};
    sensors::TacticalPriorityTier priority{sensors::TacticalPriorityTier::Urgent};
    geometry::Point3D position{};
    ColorRgba color{palette::kWarning};
};

struct DecisionRenderFrame {
    time::Timestamp generated_at{};
    std::uint64_t plan_sequence{0U};
    std::uint64_t plan_revision{0U};
    sensors::ThreatLevel overall_threat{sensors::ThreatLevel::None};
    bool replan_triggered{false};
    double anim_phase{0.0};
    std::optional<std::uint64_t> active_floor_filter{};

    std::size_t best_route_count{0U};
    std::size_t safe_route_count{0U};
    std::size_t blocked_route_count{0U};
    std::size_t isolation_count{0U};
    std::size_t mission_count{0U};
    std::size_t replan_diff_count{0U};
    std::size_t command_suggestion_count{0U};

    std::vector<RouteRibbonVisual> route_summaries{};
    std::vector<BlockedSegmentVisual> blocked_segments{};
    std::vector<IsolationActuatorVisual> isolations{};

    std::vector<TwinLineSegment> best_route_lines{};
    std::vector<TwinLineSegment> safe_route_lines{};
    std::vector<TwinLineSegment> blocked_route_lines{};
    std::vector<TwinLineSegment> replan_diff_lines{};
    std::vector<TwinLineSegment> mission_route_lines{};

    std::vector<TwinMeshData> safe_shield_meshes{};
    std::vector<TwinMeshData> blocked_marker_meshes{};
    std::vector<TwinMeshData> isolation_meshes{};
    std::vector<TwinMeshData> replan_badge_meshes{};
    std::vector<TwinLabelItem> labels{};

    DecisionRenderFrame() = default;
    DecisionRenderFrame(const DecisionRenderFrame& other);
    DecisionRenderFrame(DecisionRenderFrame&& other) noexcept = default;
    DecisionRenderFrame& operator=(const DecisionRenderFrame& other);
    DecisionRenderFrame& operator=(DecisionRenderFrame&& other) noexcept = default;
    ~DecisionRenderFrame() = default;
};

// AI Decision & Tactical Visualization Renderer (Phase 4.7):
// Renders Best/Safe/Blocked routes, dynamic replan diffs, 5 isolation actuator kinds,
// mission links & risk command suggestions directly from Phases 3.7 and 3.9.
class DecisionRenderer final : public sensors::IAiDecisionSink,
                               public sensors::IAiRiskAssessmentSink {
public:
    explicit DecisionRenderer(std::string renderer_id = "dt-decision-renderer");
    ~DecisionRenderer() override = default;

    DecisionRenderer(const DecisionRenderer&) = delete;
    DecisionRenderer& operator=(const DecisionRenderer&) = delete;

    void register_node(const sensors::DecisionGraphNode& node);
    void set_room_position(std::uint64_t room_id,
                           std::uint64_t floor_id,
                           geometry::Point3D position);
    void set_floor_filter(std::optional<std::uint64_t> floor_id);
    void set_layer_toggles(bool show_best, bool show_safe, bool show_blocked) noexcept;

    [[nodiscard]] std::string sink_name() const override { return id_; }
    [[nodiscard]] core::Status on_decision_plan_updated(
        const sensors::BuildingDecisionPlan& plan) override;
    [[nodiscard]] core::Status on_risk_assessed(
        const sensors::BuildingRiskAssessment& assessment) override;

    [[nodiscard]] DecisionRenderFrame build_decision_visuals(
        const time::Timestamp& now,
        double anim_phase = 0.0) const;

private:
    [[nodiscard]] geometry::Point3D resolve_node_pos_locked(std::uint64_t node_id,
                                                            std::uint64_t fallback_room_id) const noexcept;
    [[nodiscard]] geometry::Point3D resolve_room_pos_locked(std::uint64_t room_id) const noexcept;
    [[nodiscard]] std::uint64_t resolve_room_floor_locked(std::uint64_t room_id) const noexcept;

    std::string id_;
    mutable std::mutex mutex_{};
    std::map<std::uint64_t, DecisionNodeVisualAnchor> nodes_{};
    std::map<std::uint64_t, DecisionNodeVisualAnchor> rooms_{};
    std::optional<sensors::BuildingDecisionPlan> previous_plan_{};
    std::optional<sensors::BuildingDecisionPlan> latest_plan_{};
    std::optional<sensors::BuildingRiskAssessment> latest_risk_{};
    std::optional<std::uint64_t> floor_filter_{};
    bool show_best_{true};
    bool show_safe_{true};
    bool show_blocked_{true};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_VISUALIZERS_DECISION_RENDERER_HPP
