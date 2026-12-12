#ifndef FIREVISION_SIMULATION_TIMELINE_EMERGENCY_TIMELINE_TYPES_HPP
#define FIREVISION_SIMULATION_TIMELINE_EMERGENCY_TIMELINE_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "firevision/serialization/serialization.hpp"
#include "firevision/simulation/events/event_injection_types.hpp"
#include "firevision/simulation/humans/human_behavior_types.hpp"
#include "firevision/simulation/physics/fire_dynamics_types.hpp"
#include "firevision/simulation/scenario/scenario_types.hpp"
#include "firevision/simulation/simulation_types.hpp"
#include "firevision/simulation/virtual_sensors/virtual_sensor_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::simulation {

enum class TimelinePlaybackState : std::uint8_t {
    Idle = 0U,
    Ready = 1U,
    Running = 2U,
    Paused = 3U,
    Completed = 4U
};

[[nodiscard]] constexpr const char* to_string(TimelinePlaybackState st) noexcept {
    switch (st) {
        case TimelinePlaybackState::Idle: return "Idle";
        case TimelinePlaybackState::Ready: return "Ready";
        case TimelinePlaybackState::Running: return "Running";
        case TimelinePlaybackState::Paused: return "Paused";
        case TimelinePlaybackState::Completed: return "Completed";
    }
    return "Idle";
}

struct TimelineConfig {
    double default_step_dt_s{1.0};
    double time_scale{1.0};
    double auto_checkpoint_interval_s{10.0};
    bool stop_on_scenario_outcome{true};
};

struct IncidentTimelineMilestoneState {
    std::uint64_t event_id{0U};
    double offset_s{0.0};
    std::string event_kind{};
    std::string title{};
    std::uint64_t target_room_id{0U};
    double severity{0.5};
    bool triggered{false};
    double triggered_at_s{0.0};

    [[nodiscard]] bool operator==(const IncidentTimelineMilestoneState& other) const noexcept;
};

struct TimelineTickFrame {
    std::uint64_t tick_index{0U};
    double elapsed_s{0.0};
    time::Timestamp simulation_time{};
    std::string environment_tag{kSimulatedEnvironmentTag};

    SimulationWorldEffectsSnapshot world_effects{};
    FireDynamicsMetrics fire_metrics{};
    HumanBehaviorMetrics human_metrics{};
    VirtualSensorSimulatorStats sensor_stats{};
    ScenarioOutcomeEvaluation outcome{};
    std::vector<VirtualSensorTelemetryFrame> emitted_sensor_frames{};
    std::vector<std::uint64_t> newly_triggered_milestones{};

    TimelineTickFrame() = default;
    ~TimelineTickFrame() = default;
    TimelineTickFrame(const TimelineTickFrame& other);
    TimelineTickFrame& operator=(const TimelineTickFrame& other);
    TimelineTickFrame(TimelineTickFrame&&) noexcept = default;
    TimelineTickFrame& operator=(TimelineTickFrame&&) noexcept = default;
};

// Canonical downstream ingestion packet aligned with Phase 5 -> Phase 2 BSM flow.
struct SimulationWorldUpdatePacket {
    std::uint64_t scenario_id{0U};
    std::uint64_t building_id{0U};
    std::uint64_t tick_index{0U};
    double elapsed_s{0.0};
    time::Timestamp simulation_time{};
    std::string environment_tag{kSimulatedEnvironmentTag};

    ScenarioFacilitySnapshot facility{};
    std::vector<FireDynamicsRoomState> fire_rooms{};
    std::vector<SimulatedAgentState> human_agents{};
    std::vector<VirtualSensorTelemetryFrame> sensor_frames{};

    SimulationWorldUpdatePacket() = default;
    ~SimulationWorldUpdatePacket() = default;
    SimulationWorldUpdatePacket(const SimulationWorldUpdatePacket& other);
    SimulationWorldUpdatePacket& operator=(const SimulationWorldUpdatePacket& other);
    SimulationWorldUpdatePacket(SimulationWorldUpdatePacket&&) noexcept = default;
    SimulationWorldUpdatePacket& operator=(SimulationWorldUpdatePacket&&) noexcept = default;
};

struct TimelineCheckpoint {
    std::uint64_t checkpoint_id{0U};
    std::string label{};
    std::uint64_t tick_index{0U};
    double elapsed_s{0.0};
    std::string environment_tag{kSimulatedEnvironmentTag};
    ScenarioExecutionStatus outcome_status{ScenarioExecutionStatus::Running};
    FireDynamicsMetrics fire_metrics{};
    HumanBehaviorMetrics human_metrics{};

    TimelineCheckpoint() = default;
    ~TimelineCheckpoint() = default;
    TimelineCheckpoint(const TimelineCheckpoint& other) = default;
    TimelineCheckpoint& operator=(const TimelineCheckpoint& other) = default;
};

struct IncidentTimelineTrace final : public serialization::Serializable {
    serialization::ContractVersion version{kSimulationTimelineVersion};
    std::string environment_tag{kSimulatedEnvironmentTag};
    std::uint64_t scenario_id{0U};
    std::string scenario_name{};
    double total_elapsed_s{0.0};
    std::uint64_t total_ticks{0U};
    ScenarioExecutionStatus final_status{ScenarioExecutionStatus::Running};
    double final_scenario_score{0.0};
    FireDynamicsMetrics final_fire_metrics{};
    HumanBehaviorMetrics final_human_metrics{};
    std::vector<IncidentTimelineMilestoneState> milestones{};
    std::vector<TimelineCheckpoint> checkpoints{};

    IncidentTimelineTrace() = default;
    ~IncidentTimelineTrace() override = default;
    IncidentTimelineTrace(const IncidentTimelineTrace& other);
    IncidentTimelineTrace& operator=(const IncidentTimelineTrace& other);
    IncidentTimelineTrace(IncidentTimelineTrace&&) noexcept = default;
    IncidentTimelineTrace& operator=(IncidentTimelineTrace&&) noexcept = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return version;
    }

    [[nodiscard]] bool operator==(const IncidentTimelineTrace& other) const noexcept;
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_TIMELINE_EMERGENCY_TIMELINE_TYPES_HPP
