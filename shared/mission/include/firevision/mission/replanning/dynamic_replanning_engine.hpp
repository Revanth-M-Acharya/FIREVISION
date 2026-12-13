#ifndef FIREVISION_MISSION_REPLANNING_DYNAMIC_REPLANNING_ENGINE_HPP
#define FIREVISION_MISSION_REPLANNING_DYNAMIC_REPLANNING_ENGINE_HPP

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "firevision/mission/domain/mission_codec.hpp"
#include "firevision/mission/domain/mission_domain_types.hpp"
#include "firevision/mission/planner/mission_planner.hpp"

namespace firevision::mission::replanning {

enum class ReplanTriggerKind : std::uint8_t {
    FireSpread = 0U,
    VictimMovement = 1U,
    FirefighterUnavailable = 2U,
    RouteBlocked = 3U,
    ExplosionOrCollapse = 4U,
    SensorConfidenceChange = 5U,
    SimulationStateChange = 6U
};

[[nodiscard]] constexpr const char* to_string(ReplanTriggerKind kind) noexcept {
    switch (kind) {
        case ReplanTriggerKind::FireSpread: return "FireSpread";
        case ReplanTriggerKind::VictimMovement: return "VictimMovement";
        case ReplanTriggerKind::FirefighterUnavailable: return "FirefighterUnavailable";
        case ReplanTriggerKind::RouteBlocked: return "RouteBlocked";
        case ReplanTriggerKind::ExplosionOrCollapse: return "ExplosionOrCollapse";
        case ReplanTriggerKind::SensorConfidenceChange: return "SensorConfidenceChange";
        case ReplanTriggerKind::SimulationStateChange: return "SimulationStateChange";
    }
    return "SimulationStateChange";
}

struct ReplanTriggerEvent {
    ReplanTriggerKind kind{ReplanTriggerKind::SimulationStateChange};
    std::uint64_t entity_id{0U};
    std::string detail{};
    double severity{0.5};
};

enum class MissionDiffKind : std::uint8_t {
    Added = 0U,
    Modified = 1U,
    Removed = 2U
};

struct MissionDiff {
    MissionDiffKind kind{MissionDiffKind::Modified};
    std::optional<MissionState> old_mission{};
    std::optional<MissionState> new_mission{};
    std::string reason{};
    double confidence{1.0};
};

struct ReplanThresholds {
    double hazard_delta_threshold{0.15};
    double collapse_risk_threshold{0.85};
    double confidence_drop_threshold{0.20};
    double min_scba_margin_s{300.0};
};

struct ReplanResult {
    bool replan_triggered{false};
    bool replay_locked{false};
    std::vector<ReplanTriggerEvent> triggers{};
    std::vector<MissionDiff> diffs{};
    std::shared_ptr<const MissionSnapshot> updated_snapshot{};
    MissionValidationReport validation_report{};
    MissionDecision decision{};
};

class DynamicReplanningEngine final {
public:
    explicit DynamicReplanningEngine(ReplanThresholds thresholds = {}) noexcept
        : thresholds_(thresholds) {}

    ~DynamicReplanningEngine() = default;
    DynamicReplanningEngine(const DynamicReplanningEngine&) = delete;
    DynamicReplanningEngine& operator=(const DynamicReplanningEngine&) = delete;
    DynamicReplanningEngine(DynamicReplanningEngine&&) noexcept = default;
    DynamicReplanningEngine& operator=(DynamicReplanningEngine&&) noexcept = default;

    void set_replay_mode(bool enabled) noexcept { replay_mode_ = enabled; }
    [[nodiscard]] bool is_replay_mode() const noexcept { return replay_mode_; }
    [[nodiscard]] const ReplanThresholds& thresholds() const noexcept { return thresholds_; }

    [[nodiscard]] std::vector<ReplanTriggerEvent> detect_triggers(
        const MissionInputSnapshot& previous_input,
        const MissionInputSnapshot& current_input,
        const MissionSnapshot& previous_snapshot) const;

    [[nodiscard]] std::vector<MissionDiff> compute_diffs(
        const MissionSnapshot& old_snapshot,
        const MissionSnapshot& new_snapshot,
        const std::vector<ReplanTriggerEvent>& triggers) const;

    [[nodiscard]] ReplanResult evaluate_and_replan(
        const MissionInputSnapshot& previous_input,
        const MissionInputSnapshot& current_input,
        const MissionSnapshot& previous_snapshot,
        planner::MissionPlanner& planner) const;

private:
    ReplanThresholds thresholds_{};
    bool replay_mode_{false};
};

} // namespace firevision::mission::replanning

#endif // FIREVISION_MISSION_REPLANNING_DYNAMIC_REPLANNING_ENGINE_HPP
