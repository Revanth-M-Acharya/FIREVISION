#ifndef FIREVISION_SIMULATION_EVENTS_EVENT_INJECTION_TYPES_HPP
#define FIREVISION_SIMULATION_EVENTS_EVENT_INJECTION_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "firevision/serialization/serialization.hpp"
#include "firevision/simulation/simulation_types.hpp"

namespace firevision::simulation {

// Complete set of 16 Phase 5.2 synthetic emergency event kinds.
enum class InjectedEventKind : std::uint8_t {
    FireStarts = 0U,
    SmokeAppears = 1U,
    DoorCloses = 2U,
    DoorOpens = 3U,
    PowerFailure = 4U,
    CameraFailure = 5U,
    SensorFailure = 6U,
    CommunicationLoss = 7U,
    Explosion = 8U,
    Flashover = 9U,
    WaterLeakage = 10U,
    GasRelease = 11U,
    VictimCollapse = 12U,
    FirefighterMayday = 13U,
    PassAlarm = 14U,
    ManualOverride = 15U
};

inline constexpr std::size_t kInjectedEventKindCount = 16U;

[[nodiscard]] constexpr const char* to_string(InjectedEventKind k) noexcept {
    switch (k) {
        case InjectedEventKind::FireStarts: return "FireStarts";
        case InjectedEventKind::SmokeAppears: return "SmokeAppears";
        case InjectedEventKind::DoorCloses: return "DoorCloses";
        case InjectedEventKind::DoorOpens: return "DoorOpens";
        case InjectedEventKind::PowerFailure: return "PowerFailure";
        case InjectedEventKind::CameraFailure: return "CameraFailure";
        case InjectedEventKind::SensorFailure: return "SensorFailure";
        case InjectedEventKind::CommunicationLoss: return "CommunicationLoss";
        case InjectedEventKind::Explosion: return "Explosion";
        case InjectedEventKind::Flashover: return "Flashover";
        case InjectedEventKind::WaterLeakage: return "WaterLeakage";
        case InjectedEventKind::GasRelease: return "GasRelease";
        case InjectedEventKind::VictimCollapse: return "VictimCollapse";
        case InjectedEventKind::FirefighterMayday: return "FirefighterMayday";
        case InjectedEventKind::PassAlarm: return "PassAlarm";
        case InjectedEventKind::ManualOverride: return "ManualOverride";
    }
    return "FireStarts";
}

enum class SimulationEventPriority : std::uint8_t {
    Low = 0U,
    Normal = 1U,
    High = 2U,
    Critical = 3U
};

[[nodiscard]] constexpr const char* to_string(SimulationEventPriority p) noexcept {
    switch (p) {
        case SimulationEventPriority::Low: return "Low";
        case SimulationEventPriority::Normal: return "Normal";
        case SimulationEventPriority::High: return "High";
        case SimulationEventPriority::Critical: return "Critical";
    }
    return "Normal";
}

enum class DependencyMode : std::uint8_t {
    AllRequired = 0U,
    AnyRequired = 1U
};

enum class InjectedEventStatus : std::uint8_t {
    Pending = 0U,
    Executed = 1U,
    RolledBack = 2U,
    DependencyBlocked = 3U
};

[[nodiscard]] constexpr const char* to_string(InjectedEventStatus s) noexcept {
    switch (s) {
        case InjectedEventStatus::Pending: return "Pending";
        case InjectedEventStatus::Executed: return "Executed";
        case InjectedEventStatus::RolledBack: return "RolledBack";
        case InjectedEventStatus::DependencyBlocked: return "DependencyBlocked";
    }
    return "Pending";
}

struct InjectedEventSpec {
    std::uint64_t event_id{0U};
    InjectedEventKind kind{InjectedEventKind::FireStarts};
    SimulationEventPriority priority{SimulationEventPriority::Normal};
    std::uint32_t priority_tiebreak{0U};
    double trigger_time_s{0.0};
    std::uint64_t trigger_time_ns{0ULL};
    std::vector<std::uint64_t> depends_on_event_ids{};
    DependencyMode dependency_mode{DependencyMode::AllRequired};

    std::uint64_t target_building_id{1U};
    std::uint64_t target_floor_id{0U};
    std::uint64_t target_room_id{0U};
    std::uint64_t target_door_id{0U};
    std::uint64_t target_sensor_id{0U};
    std::uint64_t target_camera_id{0U};
    std::uint64_t target_zone_id{0U};
    std::uint64_t target_occupant_id{0U};
    std::uint64_t target_firefighter_id{0U};

    double magnitude{1.0};
    double duration_s{0.0};
    std::string manual_override_key{};
    std::string manual_override_value{};
    std::string notes{};
    std::string environment_tag{kSimulatedEnvironmentTag};

    InjectedEventSpec() = default;
    ~InjectedEventSpec() = default;
    InjectedEventSpec(const InjectedEventSpec& other);
    InjectedEventSpec& operator=(const InjectedEventSpec& other);
    InjectedEventSpec(InjectedEventSpec&&) noexcept = default;
    InjectedEventSpec& operator=(InjectedEventSpec&&) noexcept = default;

    [[nodiscard]] bool operator==(const InjectedEventSpec& other) const noexcept;
};

struct RoomEventEffectState {
    std::uint64_t room_id{0U};
    bool has_active_fire{false};
    double fire_intensity_kw{0.0};
    double smoke_density_ratio{0.0};
    double water_depth_m{0.0};
    double gas_ppm{0.0};
    double explosion_damage_ratio{0.0};
    bool flashover_occurred{false};
    bool power_lost{false};

    [[nodiscard]] bool operator==(const RoomEventEffectState& other) const noexcept;
};

struct ManualOverrideRecord {
    std::uint64_t source_event_id{0U};
    double applied_time_s{0.0};
    std::string key{};
    std::string value{};

    [[nodiscard]] bool operator==(const ManualOverrideRecord& other) const noexcept;
};

struct SimulationWorldEffectsSnapshot {
    std::string environment_tag{kSimulatedEnvironmentTag};
    std::map<std::uint64_t, RoomEventEffectState> room_effects{};
    std::map<std::uint64_t, bool> door_open_states{};
    std::vector<std::uint64_t> power_failed_floors{};
    bool global_power_failed{false};
    std::vector<std::uint64_t> failed_sensor_ids{};
    std::vector<std::uint64_t> failed_camera_ids{};
    std::vector<std::uint64_t> comm_loss_zones{};
    std::vector<std::uint64_t> collapsed_occupant_ids{};
    std::vector<std::uint64_t> mayday_firefighter_ids{};
    std::vector<std::uint64_t> pass_alarm_firefighter_ids{};
    std::vector<ManualOverrideRecord> manual_overrides{};

    SimulationWorldEffectsSnapshot() = default;
    ~SimulationWorldEffectsSnapshot() = default;
    SimulationWorldEffectsSnapshot(const SimulationWorldEffectsSnapshot& other);
    SimulationWorldEffectsSnapshot& operator=(const SimulationWorldEffectsSnapshot& other);
    SimulationWorldEffectsSnapshot(SimulationWorldEffectsSnapshot&&) noexcept = default;
    SimulationWorldEffectsSnapshot& operator=(SimulationWorldEffectsSnapshot&&) noexcept = default;

    [[nodiscard]] bool operator==(const SimulationWorldEffectsSnapshot& other) const noexcept;
};

struct EventJournalEntry {
    std::uint64_t sequence_number{0U};
    std::uint64_t event_id{0U};
    InjectedEventKind kind{InjectedEventKind::FireStarts};
    SimulationEventPriority priority{SimulationEventPriority::Normal};
    double dispatched_time_s{0.0};
    std::uint64_t dispatched_time_ns{0ULL};
    bool rolled_back{false};
    SimulationWorldEffectsSnapshot prior_state{};

    EventJournalEntry() = default;
    ~EventJournalEntry() = default;
    EventJournalEntry(const EventJournalEntry& other);
    EventJournalEntry& operator=(const EventJournalEntry& other);
    EventJournalEntry(EventJournalEntry&&) noexcept = default;
    EventJournalEntry& operator=(EventJournalEntry&&) noexcept = default;

    [[nodiscard]] bool operator==(const EventJournalEntry& other) const noexcept;
};

struct EventValidationReport {
    bool valid{false};
    std::vector<std::string> errors{};
    std::vector<std::string> warnings{};

    EventValidationReport() = default;
    ~EventValidationReport() = default;
    EventValidationReport(const EventValidationReport& other);
    EventValidationReport& operator=(const EventValidationReport& other);
    EventValidationReport(EventValidationReport&&) noexcept = default;
    EventValidationReport& operator=(EventValidationReport&&) noexcept = default;
};

struct EventInjectionStats {
    std::size_t scheduled_count{0U};
    std::size_t pending_count{0U};
    std::size_t executed_count{0U};
    std::size_t rolled_back_count{0U};
    std::size_t dependency_blocked_count{0U};
    std::uint64_t bus_published_count{0U};
    std::uint64_t bus_rejected_count{0U};
    std::uint64_t rollback_count{0U};
    std::uint64_t replay_count{0U};
    std::uint64_t last_sequence_number{0U};
};

struct EventReplayBundle final : public serialization::Serializable {
    serialization::ContractVersion version{kSimulationEventJournalVersion};
    std::string environment_tag{kSimulatedEnvironmentTag};
    std::uint64_t deterministic_seed{42ULL};
    std::uint64_t start_time_ns{0ULL};
    SimulationWorldEffectsSnapshot baseline_state{};
    std::vector<InjectedEventSpec> scheduled_events{};
    std::vector<EventJournalEntry> journal{};

    EventReplayBundle() = default;
    ~EventReplayBundle() override = default;
    EventReplayBundle(const EventReplayBundle& other);
    EventReplayBundle& operator=(const EventReplayBundle& other);
    EventReplayBundle(EventReplayBundle&&) noexcept = default;
    EventReplayBundle& operator=(EventReplayBundle&&) noexcept = default;

    [[nodiscard]] std::string contract_name() const {
        return "firevision.simulation.EventReplayBundle";
    }
    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return version;
    }
    [[nodiscard]] bool is_valid() const noexcept {
        return environment_tag == kSimulatedEnvironmentTag;
    }
    [[nodiscard]] bool operator==(const EventReplayBundle& other) const noexcept;
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_EVENTS_EVENT_INJECTION_TYPES_HPP
