#ifndef FIREVISION_SIMULATION_HUMANS_HUMAN_BEHAVIOR_TYPES_HPP
#define FIREVISION_SIMULATION_HUMANS_HUMAN_BEHAVIOR_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "firevision/geometry/geometry.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/simulation/scenario/scenario_types.hpp"
#include "firevision/simulation/simulation_types.hpp"

namespace firevision::simulation {

// All 16 required Phase 5.4 synthetic human & responder behavior states.
enum class HumanBehaviorKind : std::uint8_t {
    Walking = 0U,
    Running = 1U,
    Searching = 2U,
    Waiting = 3U,
    Helping = 4U,
    Panic = 5U,
    Confusion = 6U,
    FollowingCrowd = 7U,
    AvoidingFire = 8U,
    AvoidingSmoke = 9U,
    DoorCongestion = 10U,
    StairCongestion = 11U,
    CrowdFormation = 12U,
    FirefighterSearchPattern = 13U,
    RescueBehaviour = 14U,
    VictimAssistance = 15U
};

inline constexpr std::size_t kHumanBehaviorKindCount = 16U;

[[nodiscard]] constexpr const char* to_string(HumanBehaviorKind b) noexcept {
    switch (b) {
        case HumanBehaviorKind::Walking: return "Walking";
        case HumanBehaviorKind::Running: return "Running";
        case HumanBehaviorKind::Searching: return "Searching";
        case HumanBehaviorKind::Waiting: return "Waiting";
        case HumanBehaviorKind::Helping: return "Helping";
        case HumanBehaviorKind::Panic: return "Panic";
        case HumanBehaviorKind::Confusion: return "Confusion";
        case HumanBehaviorKind::FollowingCrowd: return "FollowingCrowd";
        case HumanBehaviorKind::AvoidingFire: return "AvoidingFire";
        case HumanBehaviorKind::AvoidingSmoke: return "AvoidingSmoke";
        case HumanBehaviorKind::DoorCongestion: return "DoorCongestion";
        case HumanBehaviorKind::StairCongestion: return "StairCongestion";
        case HumanBehaviorKind::CrowdFormation: return "CrowdFormation";
        case HumanBehaviorKind::FirefighterSearchPattern: return "FirefighterSearchPattern";
        case HumanBehaviorKind::RescueBehaviour: return "RescueBehaviour";
        case HumanBehaviorKind::VictimAssistance: return "VictimAssistance";
    }
    return "Walking";
}

struct SimRoomNode {
    std::uint64_t room_id{0U};
    std::uint64_t floor_id{1U};
    geometry::Point3D center{};
    bool is_exit{false};
    bool is_stairwell{false};
    std::size_t door_congestion_threshold{4U};
    std::size_t stair_congestion_threshold{6U};
    double door_flow_rate_per_s{1.5};
};

struct SimPortalEdge {
    std::uint64_t from_room_id{0U};
    std::uint64_t to_room_id{0U};
    std::uint64_t door_id{0U};
    double distance_m{8.0};
    bool open{true};
};

struct SimulatedFacilityTopology {
    std::string environment_tag{kSimulatedEnvironmentTag};
    std::map<std::uint64_t, SimRoomNode> rooms{};
    std::vector<SimPortalEdge> edges{};

    SimulatedFacilityTopology() = default;
    ~SimulatedFacilityTopology() = default;
    SimulatedFacilityTopology(const SimulatedFacilityTopology& other);
    SimulatedFacilityTopology& operator=(const SimulatedFacilityTopology& other);
    SimulatedFacilityTopology(SimulatedFacilityTopology&&) noexcept = default;
    SimulatedFacilityTopology& operator=(SimulatedFacilityTopology&&) noexcept = default;
};

struct RoomHazardObservation {
    std::uint64_t room_id{0U};
    bool has_fire{false};
    double smoke_density_ratio{0.0};
    double temperature_c{22.0};
    double toxic_gas_ppm{0.0};
};

struct HumanHazardInputs {
    std::string environment_tag{kSimulatedEnvironmentTag};
    std::map<std::uint64_t, RoomHazardObservation> room_hazards{};
    std::map<std::uint64_t, bool> door_open_overrides{};
    std::vector<std::uint64_t> collapsed_agent_ids{};
    std::vector<std::uint64_t> mayday_firefighter_ids{};

    HumanHazardInputs() = default;
    ~HumanHazardInputs() = default;
    HumanHazardInputs(const HumanHazardInputs& other);
    HumanHazardInputs& operator=(const HumanHazardInputs& other);
    HumanHazardInputs(HumanHazardInputs&&) noexcept = default;
    HumanHazardInputs& operator=(HumanHazardInputs&&) noexcept = default;
};

struct SimulatedAgentState {
    std::uint64_t agent_id{0U};
    sensors::TrackedPersonRole role{sensors::TrackedPersonRole::People};
    SimulatedResponderBehavior responder_mode{SimulatedResponderBehavior::Idle};
    HumanBehaviorKind behavior{HumanBehaviorKind::Walking};

    std::uint64_t floor_id{1U};
    std::uint64_t room_id{0U};
    std::uint64_t target_room_id{0U};
    std::uint64_t assisting_agent_id{0U};
    geometry::Point3D position{};
    double distance_progress_m{0.0};
    double speed_mps{1.35};
    double mobility_factor{1.0};
    double panic_level{0.0};
    double health_percent{100.0};
    double scba_pressure_bar{290.0};
    double heart_rate_bpm{85.0};
    double body_temperature_c{37.0};

    bool alarm_heard{true};
    bool collapsed{false};
    bool evacuated{false};
    bool trapped{false};
    bool mayday{false};
    std::vector<std::uint64_t> visited_rooms{};
    std::string environment_tag{kSimulatedEnvironmentTag};

    SimulatedAgentState() = default;
    ~SimulatedAgentState() = default;
    SimulatedAgentState(const SimulatedAgentState& other);
    SimulatedAgentState& operator=(const SimulatedAgentState& other);
    SimulatedAgentState(SimulatedAgentState&&) noexcept = default;
    SimulatedAgentState& operator=(SimulatedAgentState&&) noexcept = default;

    [[nodiscard]] bool operator==(const SimulatedAgentState& other) const noexcept;
};

struct HumanBehaviorMetrics {
    std::size_t total_agents{0U};
    std::size_t active_inside_count{0U};
    std::size_t evacuated_count{0U};
    std::size_t collapsed_count{0U};
    std::size_t trapped_count{0U};
    std::size_t congested_room_count{0U};
    std::size_t crowd_room_count{0U};
    double average_panic_level{0.0};
    std::map<HumanBehaviorKind, std::size_t> behavior_histogram{};
    std::uint64_t room_transitions_count{0U};
    std::uint64_t rescues_completed{0U};
    std::uint64_t bus_published_count{0U};
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_HUMANS_HUMAN_BEHAVIOR_TYPES_HPP
