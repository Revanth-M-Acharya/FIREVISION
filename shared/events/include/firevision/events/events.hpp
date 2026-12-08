#ifndef FIREVISION_EVENTS_EVENTS_HPP
#define FIREVISION_EVENTS_EVENTS_HPP

#include <cstddef>
#include <cstdint>
#include <string>

#include "firevision/time/time.hpp"

namespace firevision::events {

/**
 * @brief Strongly typed event category identifier (no business events in Phase 1.5).
 */
struct EventType {
    std::uint32_t code{0U};
    std::string name{};

    [[nodiscard]] constexpr bool operator==(const EventType& other) const noexcept {
        return code == other.code;
    }
};

/**
 * @brief Base immutable event envelope for internal architecture.
 */
struct Event {
    EventType type{};
    std::uint64_t sequence_id{0U};
    time::Timestamp timestamp{};
    std::string source_component{};
};

/**
 * @brief Abstract listener notified when matching events are dispatched.
 */
class EventListener {
public:
    virtual ~EventListener() = default;
    virtual void on_event(const Event& event) = 0;
};

/**
 * @brief Handle representing an active subscription.
 */
class EventSubscription {
public:
    virtual ~EventSubscription() = default;
    [[nodiscard]] virtual std::uint64_t subscription_id() const noexcept = 0;
    [[nodiscard]] virtual bool is_active() const noexcept = 0;
    virtual void unsubscribe() noexcept = 0;
};

/**
 * @brief Abstract bounded event queue interface (no threading or implementation in Phase 1.5).
 */
class EventQueue {
public:
    virtual ~EventQueue() = default;
    [[nodiscard]] virtual bool push(const Event& event) = 0;
    [[nodiscard]] virtual bool try_pop(Event& out_event) = 0;
    [[nodiscard]] virtual std::size_t size() const noexcept = 0;
    [[nodiscard]] virtual std::size_t capacity() const noexcept = 0;
};

/**
 * @brief Abstract Publish / Subscribe / Dispatch API (interface only).
 */
class EventDispatcher {
public:
    virtual ~EventDispatcher() = default;

    // Publish API
    virtual bool publish(const Event& event) = 0;

    // Subscribe API
    [[nodiscard]] virtual std::uint64_t subscribe(EventType type, EventListener& listener) = 0;
    virtual void unsubscribe(std::uint64_t subscription_id) noexcept = 0;

    // Dispatch API
    [[nodiscard]] virtual std::size_t dispatch_pending() = 0;
};

} // namespace firevision::events

#endif // FIREVISION_EVENTS_EVENTS_HPP
