#ifndef FIREVISION_SIMULATION_TIMELINE_EMERGENCY_TIMELINE_ENGINE_HPP
#define FIREVISION_SIMULATION_TIMELINE_EMERGENCY_TIMELINE_ENGINE_HPP

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/simulation/events/event_injection_engine.hpp"
#include "firevision/simulation/humans/human_behavior_simulator.hpp"
#include "firevision/simulation/physics/fire_dynamics_simulator.hpp"
#include "firevision/simulation/scenario/scenario_engine.hpp"
#include "firevision/simulation/timeline/emergency_timeline_types.hpp"
#include "firevision/simulation/virtual_sensors/virtual_sensor_simulator.hpp"
#include "firevision/time/time_sync.hpp"

namespace firevision::simulation {

class TimelineTraceCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_binary(
        const IncidentTimelineTrace& trace);
    [[nodiscard]] static core::Result<IncidentTimelineTrace> deserialize_binary(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const IncidentTimelineTrace& trace);
    [[nodiscard]] static core::Status save_binary_file(
        const IncidentTimelineTrace& trace,
        const std::string& file_path);
    [[nodiscard]] static core::Result<IncidentTimelineTrace> load_binary_file(
        const std::string& file_path);
};

// Unified Emergency Timeline Engine (Phase 5.6).
// Coordinates ScenarioEngine (5.1), EventInjectionEngine (5.2), VirtualSensorSimulator (5.3),
// HumanBehaviorSimulator (5.4), and FireDynamicsSimulator (5.5) over a coherent incident timeline
// with playback lifecycle controls, time-scaling, checkpoints, deterministic seek/reset, and
// binary/JSON incident trace export.
class EmergencyTimelineEngine final {
public:
    explicit EmergencyTimelineEngine(std::string engine_id = "sim-emergency-timeline",
                                     TimelineConfig config = TimelineConfig{});
    ~EmergencyTimelineEngine() = default;

    EmergencyTimelineEngine(const EmergencyTimelineEngine&) = delete;
    EmergencyTimelineEngine& operator=(const EmergencyTimelineEngine&) = delete;

    void attach_event_bus(events::EventBus* bus) noexcept;

    [[nodiscard]] core::Status initialize(const ScenarioDefinition& scenario);
    [[nodiscard]] core::Status initialize_preset(ScenarioPresetKind preset,
                                                   std::uint64_t seed = 42ULL);

    [[nodiscard]] core::Status start();
    void pause();
    [[nodiscard]] core::Status resume();
    void stop();
    [[nodiscard]] core::Status set_time_scale(double scale);

    [[nodiscard]] core::Result<TimelineTickFrame> step(double dt_seconds = -1.0);
    [[nodiscard]] core::Result<TimelineTickFrame> run_until(double target_elapsed_s,
                                                            double step_dt_s = -1.0);
    [[nodiscard]] core::Status seek_to(double target_elapsed_s, double step_dt_s = -1.0);
    [[nodiscard]] core::Result<std::uint64_t> inject_runtime_event(InjectedEventSpec spec);
    [[nodiscard]] core::Result<TimelineCheckpoint> capture_checkpoint(
        const std::string& label = "manual");

    void reset();

    [[nodiscard]] SimulationWorldUpdatePacket latest_world_packet() const;
    [[nodiscard]] IncidentTimelineTrace export_trace() const;
    [[nodiscard]] std::vector<IncidentTimelineMilestoneState> milestones() const;
    [[nodiscard]] std::vector<TimelineCheckpoint> checkpoints() const;
    [[nodiscard]] std::optional<TimelineTickFrame> latest_tick() const;
    [[nodiscard]] TimelinePlaybackState playback_state() const noexcept;
    [[nodiscard]] time::Timestamp simulation_time() const noexcept;
    [[nodiscard]] double elapsed_seconds() const noexcept;
    [[nodiscard]] double time_scale() const noexcept;
    [[nodiscard]] std::uint64_t tick_count() const noexcept;

    // Read-only sub-engine accessors for downstream verification & inspection.
    [[nodiscard]] const ScenarioEngine& scenario_engine() const noexcept { return scenario_engine_; }
    [[nodiscard]] const EventInjectionEngine& event_engine() const noexcept { return event_engine_; }
    [[nodiscard]] const VirtualSensorSimulator& sensor_simulator() const noexcept {
        return sensor_sim_;
    }
    [[nodiscard]] const HumanBehaviorSimulator& human_simulator() const noexcept {
        return human_sim_;
    }
    [[nodiscard]] const FireDynamicsSimulator& fire_simulator() const noexcept {
        return fire_sim_;
    }

private:
    [[nodiscard]] core::Result<TimelineTickFrame> step_locked(double dt_seconds);
    [[nodiscard]] core::Status reinitialize_from_stored_locked();
    void record_checkpoint_locked(const std::string& label);

    std::string id_;
    TimelineConfig config_{};
    mutable std::mutex mutex_{};
    events::EventBus* event_bus_{nullptr};

    std::optional<ScenarioDefinition> active_def_{};
    std::optional<ScenarioFacilitySnapshot> active_facility_{};
    std::vector<InjectedEventSpec> extra_runtime_events_{};

    ScenarioEngine scenario_engine_;
    EventInjectionEngine event_engine_;
    VirtualSensorSimulator sensor_sim_;
    HumanBehaviorSimulator human_sim_;
    FireDynamicsSimulator fire_sim_;

    TimelinePlaybackState playback_state_{TimelinePlaybackState::Idle};
    double elapsed_s_{0.0};
    double next_checkpoint_s_{10.0};
    std::uint64_t tick_index_{0U};
    std::uint64_t next_checkpoint_id_{1U};

    std::vector<IncidentTimelineMilestoneState> milestones_{};
    std::vector<TimelineCheckpoint> checkpoints_{};
    std::optional<TimelineTickFrame> latest_tick_{};
    std::vector<VirtualSensorTelemetryFrame> latest_sensor_frames_{};
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_TIMELINE_EMERGENCY_TIMELINE_ENGINE_HPP
