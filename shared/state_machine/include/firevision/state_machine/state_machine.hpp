#ifndef FIREVISION_STATE_MACHINE_STATE_MACHINE_HPP
#define FIREVISION_STATE_MACHINE_STATE_MACHINE_HPP

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "firevision/time/time.hpp"

namespace firevision::state_machine {

/**
 * @brief Generic strongly typed state identifier.
 */
struct StateId {
    std::uint32_t value{0U};

    [[nodiscard]] constexpr bool operator==(const StateId& other) const noexcept {
        return value == other.value;
    }
    [[nodiscard]] constexpr bool operator!=(const StateId& other) const noexcept {
        return value != other.value;
    }
    [[nodiscard]] constexpr bool operator<(const StateId& other) const noexcept {
        return value < other.value;
    }
};

/**
 * @brief Generic state descriptor.
 */
struct State {
    StateId id{};
    std::string name{};
};

/**
 * @brief Generic event passed into a state machine.
 */
struct StateEvent {
    std::uint32_t event_code{0U};
    std::string name{};
    time::Timestamp occurred_at{};
};

/**
 * @brief Generic context passed to guards and actions.
 */
struct StateContext {
    StateId current_state{};
    time::Timestamp timestamp{};
};

/**
 * @brief Guard predicate determining whether a transition is permitted.
 */
using TransitionGuard = std::function<bool(const StateContext&, const StateEvent&)>;

/**
 * @brief Action callback executed on a valid transition.
 */
using TransitionAction = std::function<void(const StateContext&, const StateEvent&)>;

/**
 * @brief Generic transition rule between two states.
 */
struct Transition {
    StateId from{};
    StateId to{};
    std::uint32_t event_code{0U};
    TransitionGuard guard{};
    TransitionAction action{};
};

/**
 * @brief Immutable record of a completed state transition.
 */
struct StateHistoryEntry {
    StateId from{};
    StateId to{};
    std::uint32_t event_code{0U};
    time::Timestamp transitioned_at{};
};

/**
 * @brief Abstract transition history interface.
 */
class StateHistory {
public:
    virtual ~StateHistory() = default;
    virtual void record(const StateHistoryEntry& entry) = 0;
    [[nodiscard]] virtual std::vector<StateHistoryEntry> entries() const = 0;
};

/**
 * @brief Observer notified on state entry, exit, or transition.
 */
class StateObserver {
public:
    virtual ~StateObserver() = default;
    virtual void on_transition(const StateHistoryEntry& entry) = 0;
};

/**
 * @brief Generic lifecycle interface for state-machine-managed components.
 */
class Lifecycle {
public:
    virtual ~Lifecycle() = default;
    [[nodiscard]] virtual bool initialize(StateId initial_state) = 0;
    virtual void shutdown() noexcept = 0;
};

/**
 * @brief Abstract generic state machine interface (no business states or timers).
 */
class StateMachine : public Lifecycle {
public:
    ~StateMachine() override = default;

    [[nodiscard]] virtual StateId current_state() const noexcept = 0;
    virtual void add_state(const State& state) = 0;
    virtual void add_transition(const Transition& transition) = 0;
    [[nodiscard]] virtual bool handle_event(const StateEvent& event) = 0;
    virtual void add_observer(StateObserver& observer) = 0;
};

} // namespace firevision::state_machine

#endif // FIREVISION_STATE_MACHINE_STATE_MACHINE_HPP
