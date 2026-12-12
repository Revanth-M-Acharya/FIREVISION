#ifndef FIREVISION_SIMULATION_HUMANS_HUMAN_BEHAVIOR_SIMULATOR_HPP
#define FIREVISION_SIMULATION_HUMANS_HUMAN_BEHAVIOR_SIMULATOR_HPP

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/simulation/events/event_injection_types.hpp"
#include "firevision/simulation/humans/human_behavior_types.hpp"
#include "firevision/simulation/scenario/scenario_types.hpp"
#include "firevision/simulation/virtual_sensors/virtual_sensor_types.hpp"
#include "firevision/time/time_sync.hpp"

namespace firevision::simulation {

// Builds a topological navigation graph and initial actor population from a Phase 5.1 snapshot.
[[nodiscard]] SimulatedFacilityTopology build_topology_from_facility(
    const ScenarioFacilitySnapshot& facility);

// Translates Phase 5.2 world effects into Phase 5.4 room hazards, door closures, and agent collapses.
[[nodiscard]] HumanHazardInputs hazards_from_world_effects(
    const SimulationWorldEffectsSnapshot& effects);

// Single-Owner Deterministic Human & Responder Behaviour Simulator (Phase 5.4).
// Simulates all 8 person roles and all 16 crowd, evasion, congestion, search, and rescue behaviors
// purely synthetically with zero Phase 6 mission logic and zero Digital Twin rendering coupling.
class HumanBehaviorSimulator final {
public:
    explicit HumanBehaviorSimulator(std::string simulator_id = "sim-human-behavior",
                                    std::uint64_t start_time_ns = 0ULL,
                                    std::uint64_t seed = 42ULL);
    ~HumanBehaviorSimulator() = default;

    HumanBehaviorSimulator(const HumanBehaviorSimulator&) = delete;
    HumanBehaviorSimulator& operator=(const HumanBehaviorSimulator&) = delete;

    void attach_event_bus(events::EventBus* bus) noexcept;

    void set_topology(SimulatedFacilityTopology topology);
    [[nodiscard]] core::Status init_from_facility(const ScenarioFacilitySnapshot& facility);
    [[nodiscard]] core::Status add_agent(SimulatedAgentState agent);

    // Advances agent behaviors, navigation, crowd dynamics, congestion, and synthetic
    // search/rescue motion by dt_seconds.
    void step(double dt_seconds, const HumanHazardInputs& hazards = HumanHazardInputs{});

    // Projects current room occupant counts, motion, radar targets, and responder telemetry into
    // a Phase 5.3 VirtualEnvironmentStimulus snapshot.
    [[nodiscard]] VirtualEnvironmentStimulus export_to_stimulus(
        const VirtualEnvironmentStimulus& baseline = VirtualEnvironmentStimulus{}) const;

    void reset();

    [[nodiscard]] std::optional<SimulatedAgentState> find_agent(std::uint64_t agent_id) const;
    [[nodiscard]] std::vector<SimulatedAgentState> agents() const;
    [[nodiscard]] HumanBehaviorMetrics metrics() const;
    [[nodiscard]] time::Timestamp simulation_time() const noexcept;
    [[nodiscard]] double elapsed_seconds() const noexcept;

private:
    struct NeighborChoice {
        std::uint64_t next_room_id{0U};
        double edge_distance_m{8.0};
        bool open{true};
    };

    [[nodiscard]] bool is_door_open_locked(std::uint64_t door_id,
                                           bool edge_default_open,
                                           const HumanHazardInputs& hazards) const noexcept;
    [[nodiscard]] std::optional<std::uint64_t> shortest_safe_next_hop_locked(
        std::uint64_t from_room,
        bool prefer_avoid_fire,
        bool avoid_smoke,
        bool toward_exit,
        std::uint64_t explicit_goal_room,
        const HumanHazardInputs& hazards) const;
    [[nodiscard]] std::vector<NeighborChoice> neighbors_of_locked(
        std::uint64_t room_id,
        const HumanHazardInputs& hazards) const;
    void emit_movement_bus_locked(const SimulatedAgentState& agent,
                                  std::uint64_t prev_room,
                                  double elapsed_s);

    std::string id_;
    std::uint64_t seed_{42ULL};
    std::uint64_t start_time_ns_{0ULL};
    mutable std::mutex mutex_{};
    DeterministicPrng prng_{42ULL};
    events::EventBus* event_bus_{nullptr};
    time::SimulationClock sim_clock_{"sim-human-clock", 0ULL, time::ClockDomain::Steady};

    SimulatedFacilityTopology topology_{};
    std::map<std::uint64_t, SimulatedAgentState> agents_{};
    std::map<std::uint64_t, SimulatedAgentState> initial_agents_{};
    std::uint64_t room_transitions_count_{0U};
    std::uint64_t rescues_completed_{0U};
    std::uint64_t congested_room_count_{0U};
    std::uint64_t crowd_room_count_{0U};
    std::uint64_t bus_published_count_{0U};
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_HUMANS_HUMAN_BEHAVIOR_SIMULATOR_HPP
