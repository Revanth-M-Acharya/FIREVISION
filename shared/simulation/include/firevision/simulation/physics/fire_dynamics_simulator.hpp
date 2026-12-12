#ifndef FIREVISION_SIMULATION_PHYSICS_FIRE_DYNAMICS_SIMULATOR_HPP
#define FIREVISION_SIMULATION_PHYSICS_FIRE_DYNAMICS_SIMULATOR_HPP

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
#include "firevision/simulation/physics/fire_dynamics_types.hpp"
#include "firevision/simulation/scenario/scenario_types.hpp"
#include "firevision/simulation/virtual_sensors/virtual_sensor_types.hpp"
#include "firevision/time/time_sync.hpp"

namespace firevision::simulation {

// Fast, deterministic zone-compartment Fire Dynamics Simulator (Phase 5.5).
// Models heat release, smoke/CO/CO2/visibility/toxicity, material burning, flashover,
// backdraft, sprinkler & manual suppression, HVAC dampers, door/window ventilation,
// horizontal room ignition, and buoyant upward floor spread (NOT CFD/FDS).
class FireDynamicsSimulator final {
public:
    explicit FireDynamicsSimulator(std::string simulator_id = "sim-fire-dynamics",
                                   std::uint64_t start_time_ns = 0ULL);
    ~FireDynamicsSimulator() = default;

    FireDynamicsSimulator(const FireDynamicsSimulator&) = delete;
    FireDynamicsSimulator& operator=(const FireDynamicsSimulator&) = delete;

    void attach_event_bus(events::EventBus* bus) noexcept;

    [[nodiscard]] core::Status init_from_scenario(
        const ScenarioDefinition& scenario,
        const ScenarioFacilitySnapshot& facility);

    [[nodiscard]] core::Status add_room(FireDynamicsRoomState room);
    void add_portal(FireDynamicsPortal portal);
    void set_hvac(FireDynamicsHvacState hvac);
    void set_weather(ScenarioWeatherSpec weather);

    [[nodiscard]] core::Status ignite_room(std::uint64_t room_id,
                                           double hrr_kw = 250.0,
                                           double smoke_density = 0.25,
                                           double temp_c = 180.0);
    [[nodiscard]] core::Status set_suppression(std::uint64_t room_id,
                                               double suppression_kw,
                                               bool activate_sprinkler = false);
    [[nodiscard]] core::Status set_door_open(std::uint64_t door_id, bool open);
    [[nodiscard]] core::Status set_window_open(std::uint64_t room_id, bool open);

    // Advances thermodynamic & smoke/gas transport deterministically by dt_seconds.
    // Optionally integrates Phase 5.2 injected world effects directly.
    void step(double dt_seconds,
              const SimulationWorldEffectsSnapshot& effects = SimulationWorldEffectsSnapshot{});

    [[nodiscard]] VirtualEnvironmentStimulus export_to_stimulus(
        const VirtualEnvironmentStimulus& baseline = VirtualEnvironmentStimulus{}) const;
    [[nodiscard]] HumanHazardInputs export_to_human_hazards(
        const HumanHazardInputs& baseline = HumanHazardInputs{}) const;

    void reset();

    [[nodiscard]] std::optional<FireDynamicsRoomState> find_room(std::uint64_t room_id) const;
    [[nodiscard]] std::vector<FireDynamicsRoomState> rooms() const;
    [[nodiscard]] std::vector<FireDynamicsPortal> portals() const;
    [[nodiscard]] FireDynamicsHvacState hvac_state() const;
    [[nodiscard]] FireDynamicsMetrics metrics() const;
    [[nodiscard]] time::Timestamp simulation_time() const noexcept;
    [[nodiscard]] double elapsed_seconds() const noexcept;

private:
    void apply_injected_effects_locked(const SimulationWorldEffectsSnapshot& effects);
    void step_substep_locked(double dt_s, double elapsed_s);
    void emit_room_bus_event_locked(events::SupportedEventKind kind,
                                    std::uint64_t room_id,
                                    const std::string& summary,
                                    events::EventPriority prio,
                                    double elapsed_s);

    std::string id_;
    std::uint64_t start_time_ns_{0ULL};
    mutable std::mutex mutex_{};
    events::EventBus* event_bus_{nullptr};
    time::SimulationClock sim_clock_{"sim-fire-clock", 0ULL, time::ClockDomain::Steady};

    ScenarioWeatherSpec weather_{};
    FireDynamicsHvacState hvac_{};
    FireDynamicsHvacState initial_hvac_{};
    std::map<std::uint64_t, FireDynamicsRoomState> rooms_{};
    std::map<std::uint64_t, FireDynamicsRoomState> initial_rooms_{};
    std::vector<FireDynamicsPortal> portals_{};
    std::vector<FireDynamicsPortal> initial_portals_{};
    std::vector<FireOriginSpec> delayed_origins_{};
    std::vector<FireOriginSpec> initial_delayed_origins_{};
    std::size_t backdraft_events_{0U};
    std::uint64_t bus_published_count_{0U};
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_PHYSICS_FIRE_DYNAMICS_SIMULATOR_HPP
