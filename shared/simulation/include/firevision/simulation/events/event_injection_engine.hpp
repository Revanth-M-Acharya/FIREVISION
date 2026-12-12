#ifndef FIREVISION_SIMULATION_EVENTS_EVENT_INJECTION_ENGINE_HPP
#define FIREVISION_SIMULATION_EVENTS_EVENT_INJECTION_ENGINE_HPP

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/simulation/events/event_injection_types.hpp"
#include "firevision/simulation/scenario/scenario_types.hpp"
#include "firevision/time/time_sync.hpp"

namespace firevision::simulation {

class EventInjectionValidator final {
public:
    [[nodiscard]] static EventValidationReport validate_event(const InjectedEventSpec& spec);
    [[nodiscard]] static EventValidationReport validate_schedule(
        const std::vector<InjectedEventSpec>& schedule);
};

class EventInjectionReplayCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize_binary(
        const EventReplayBundle& bundle);
    [[nodiscard]] static core::Result<EventReplayBundle> deserialize_binary(
        const std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string to_json(const EventReplayBundle& bundle);
    [[nodiscard]] static core::Status save_binary_file(
        const EventReplayBundle& bundle,
        const std::string& file_path);
    [[nodiscard]] static core::Result<EventReplayBundle> load_binary_file(
        const std::string& file_path);
};

// Maps every synthetic injected event kind to canonical Phase 2.9.2 SupportedEventKind
// and SimulationEventPriority to EventPriority for optional EventBus publication.
[[nodiscard]] events::SupportedEventKind to_supported_bus_kind(InjectedEventKind kind) noexcept;
[[nodiscard]] events::EventPriority to_bus_priority(SimulationEventPriority priority) noexcept;
[[nodiscard]] std::optional<InjectedEventKind> parse_injected_event_kind(
    const std::string& name) noexcept;
[[nodiscard]] InjectedEventSpec milestone_to_injected_event(
    const ScenarioTimelineMilestone& milestone,
    std::uint64_t event_id,
    std::uint64_t building_id = 1U);

// Single-Owner Deterministic Event Injection Engine (Phase 5.2).
// Supports timestamp/priority ordering, dependency graphs, transactional rollback,
// deterministic replay, and synthetic EventBus publication.
class EventInjectionEngine final {
public:
    explicit EventInjectionEngine(std::string engine_id = "sim-event-injector",
                                  std::uint64_t start_time_ns = 0ULL,
                                  std::uint64_t seed = 42ULL);
    ~EventInjectionEngine() = default;

    EventInjectionEngine(const EventInjectionEngine&) = delete;
    EventInjectionEngine& operator=(const EventInjectionEngine&) = delete;

    void attach_event_bus(events::EventBus* bus) noexcept;
    void set_baseline_state(SimulationWorldEffectsSnapshot baseline);

    [[nodiscard]] core::Status schedule_event(InjectedEventSpec spec);
    [[nodiscard]] core::Result<EventValidationReport> schedule_batch(
        std::vector<InjectedEventSpec> specs);
    [[nodiscard]] core::Result<std::size_t> import_scenario_timeline(
        const ScenarioDefinition& scenario,
        std::uint64_t starting_event_id = 10000U);

    [[nodiscard]] core::Result<std::uint64_t> inject_now(InjectedEventSpec spec);

    [[nodiscard]] std::size_t step_until(double target_time_s);
    [[nodiscard]] std::size_t step_by(double dt_seconds);

    [[nodiscard]] core::Status rollback_last();
    [[nodiscard]] core::Result<std::size_t> rollback_to_sequence(std::uint64_t target_sequence);
    [[nodiscard]] core::Result<std::size_t> rollback_event(std::uint64_t event_id);

    void reset_for_replay();
    void clear();
    [[nodiscard]] core::Status load_replay_bundle(const EventReplayBundle& bundle);
    [[nodiscard]] EventReplayBundle export_replay_bundle() const;

    [[nodiscard]] SimulationWorldEffectsSnapshot world_effects() const;
    [[nodiscard]] std::vector<EventJournalEntry> journal() const;
    [[nodiscard]] std::vector<InjectedEventSpec> scheduled_events() const;
    [[nodiscard]] std::optional<InjectedEventStatus> event_status(std::uint64_t event_id) const;
    [[nodiscard]] EventInjectionStats statistics() const;
    [[nodiscard]] time::Timestamp simulation_time() const noexcept;
    [[nodiscard]] double elapsed_seconds() const noexcept;

private:
    struct ManagedEvent {
        InjectedEventSpec spec{};
        InjectedEventStatus status{InjectedEventStatus::Pending};
        std::uint64_t executed_sequence{0U};
    };

    [[nodiscard]] bool are_dependencies_satisfied_locked(const InjectedEventSpec& spec) const;
    [[nodiscard]] bool would_create_cycle_locked(const InjectedEventSpec& candidate) const;
    void apply_event_effect_locked(const InjectedEventSpec& spec, double time_s);
    void emit_bus_event_locked(const InjectedEventSpec& spec, const char* action, double time_s);
    [[nodiscard]] core::Result<std::size_t> replay_journal_filtering_locked(
        std::uint64_t excluded_event_id);

    std::string id_;
    std::uint64_t seed_{42ULL};
    std::uint64_t start_time_ns_{0ULL};
    mutable std::mutex mutex_{};
    events::EventBus* event_bus_{nullptr};
    time::SimulationClock sim_clock_{"sim-event-clock", 0ULL, time::ClockDomain::Steady};

    SimulationWorldEffectsSnapshot baseline_state_{};
    SimulationWorldEffectsSnapshot current_state_{};
    std::map<std::uint64_t, ManagedEvent> schedule_{};
    std::vector<EventJournalEntry> journal_{};
    std::uint64_t next_sequence_{1U};
    std::uint64_t bus_published_count_{0U};
    std::uint64_t bus_rejected_count_{0U};
    std::uint64_t rollback_count_{0U};
    std::uint64_t replay_count_{0U};
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_EVENTS_EVENT_INJECTION_ENGINE_HPP
