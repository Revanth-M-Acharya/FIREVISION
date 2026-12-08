#ifndef FIREVISION_EVENTS_EVENT_BUS_HPP
#define FIREVISION_EVENTS_EVENT_BUS_HPP

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "firevision/events/events.hpp"
#include "firevision/time/time.hpp"

namespace firevision::events {

using SequenceNumber = std::uint64_t;
using EventTimestamp = time::Timestamp;

/**
 * @brief Delivery priority level for EventBus scheduling (higher dispatches first).
 */
enum class EventPriority : std::uint8_t {
    Low = 0U,
    Normal = 1U,
    High = 2U,
    Critical = 3U
};

/**
 * @brief Hierarchical dot-separated event topic supporting exact, prefix.*, and * matching.
 */
struct Topic {
    std::string name{};

    [[nodiscard]] bool empty() const noexcept { return name.empty(); }

    [[nodiscard]] bool matches_pattern(const std::string& pattern) const noexcept {
        if (pattern.empty() || pattern == "*") {
            return true;
        }
        if (pattern.size() >= 2U && pattern[pattern.size() - 1U] == '*' &&
            pattern[pattern.size() - 2U] == '.') {
            const std::size_t prefix_len = pattern.size() - 1U;
            return name.compare(0U, prefix_len, pattern, 0U, prefix_len) == 0;
        }
        return name == pattern;
    }

    [[nodiscard]] bool operator==(const Topic& other) const noexcept {
        return name == other.name;
    }
};

/**
 * @brief Identifies the originating service/component and optional entity ID of an event.
 */
struct EventSource {
    std::string component{};
    std::string instance_id{};
    std::uint64_t entity_id{0U};

    [[nodiscard]] bool operator==(const EventSource& other) const noexcept {
        return component == other.component && instance_id == other.instance_id &&
               entity_id == other.entity_id;
    }
};

/**
 * @brief Supported architecture-level event catalog for Phase 2.9.2 EventBus infrastructure.
 * @note MissionRequested and MissionCancelled are infrastructure event types only;
 *       mission business logic belongs strictly to future MOC services.
 */
enum class SupportedEventKind : std::uint16_t {
    Custom = 0U,
    OccupantMoved = 2001U,
    FirefighterMoved = 2002U,
    SensorUpdated = 2003U,
    SmokeChanged = 2004U,
    FireChanged = 2005U,
    HazardChanged = 2006U,
    EnvironmentChanged = 2007U,
    MissionRequested = 2008U,
    MissionCancelled = 2009U,
    BuildingUpdated = 2010U,
    CheckpointSaved = 2011U,
    CheckpointLoaded = 2012U,
    ConfigurationChanged = 2013U,
    ServiceStarted = 2014U,
    ServiceStopped = 2015U,
    HealthChanged = 2016U
};

[[nodiscard]] constexpr std::uint32_t event_code(SupportedEventKind kind) noexcept {
    return static_cast<std::uint32_t>(kind);
}

[[nodiscard]] constexpr const char* to_string(SupportedEventKind kind) noexcept {
    switch (kind) {
        case SupportedEventKind::Custom: return "Custom";
        case SupportedEventKind::OccupantMoved: return "OccupantMoved";
        case SupportedEventKind::FirefighterMoved: return "FirefighterMoved";
        case SupportedEventKind::SensorUpdated: return "SensorUpdated";
        case SupportedEventKind::SmokeChanged: return "SmokeChanged";
        case SupportedEventKind::FireChanged: return "FireChanged";
        case SupportedEventKind::HazardChanged: return "HazardChanged";
        case SupportedEventKind::EnvironmentChanged: return "EnvironmentChanged";
        case SupportedEventKind::MissionRequested: return "MissionRequested";
        case SupportedEventKind::MissionCancelled: return "MissionCancelled";
        case SupportedEventKind::BuildingUpdated: return "BuildingUpdated";
        case SupportedEventKind::CheckpointSaved: return "CheckpointSaved";
        case SupportedEventKind::CheckpointLoaded: return "CheckpointLoaded";
        case SupportedEventKind::ConfigurationChanged: return "ConfigurationChanged";
        case SupportedEventKind::ServiceStarted: return "ServiceStarted";
        case SupportedEventKind::ServiceStopped: return "ServiceStopped";
        case SupportedEventKind::HealthChanged: return "HealthChanged";
    }
    return "Custom";
}

[[nodiscard]] constexpr const char* default_topic(SupportedEventKind kind) noexcept {
    switch (kind) {
        case SupportedEventKind::Custom: return "custom.event";
        case SupportedEventKind::OccupantMoved: return "bsm.occupant.moved";
        case SupportedEventKind::FirefighterMoved: return "bsm.firefighter.moved";
        case SupportedEventKind::SensorUpdated: return "bsm.sensor.updated";
        case SupportedEventKind::SmokeChanged: return "bsm.environment.smoke_changed";
        case SupportedEventKind::FireChanged: return "bsm.environment.fire_changed";
        case SupportedEventKind::HazardChanged: return "bsm.hazard.changed";
        case SupportedEventKind::EnvironmentChanged: return "bsm.environment.changed";
        case SupportedEventKind::MissionRequested: return "mission.requested";
        case SupportedEventKind::MissionCancelled: return "mission.cancelled";
        case SupportedEventKind::BuildingUpdated: return "bsm.building.updated";
        case SupportedEventKind::CheckpointSaved: return "bsm.checkpoint.saved";
        case SupportedEventKind::CheckpointLoaded: return "bsm.checkpoint.loaded";
        case SupportedEventKind::ConfigurationChanged: return "platform.configuration.changed";
        case SupportedEventKind::ServiceStarted: return "platform.service.started";
        case SupportedEventKind::ServiceStopped: return "platform.service.stopped";
        case SupportedEventKind::HealthChanged: return "platform.health.changed";
    }
    return "custom.event";
}

[[nodiscard]] std::optional<SupportedEventKind> parse_supported_event_kind(
    std::uint32_t code) noexcept;
[[nodiscard]] EventType make_event_type(SupportedEventKind kind);

/**
 * @brief Immutable metadata carried by every BusEvent for ordering, auditing, and routing.
 */
struct EventMetadata {
    SequenceNumber sequence_number{0U};
    EventTimestamp timestamp{};
    EventSource source{};
    Topic topic{};
    EventPriority priority{EventPriority::Normal};
    std::uint64_t correlation_id{0U};
    std::vector<std::pair<std::string, std::string>> attributes{};
};

/**
 * @brief Rich production event envelope routed through EventBus.
 */
struct BusEvent {
    SupportedEventKind kind{SupportedEventKind::Custom};
    EventType type{};
    EventMetadata metadata{};
    std::string summary{};

    [[nodiscard]] Event to_legacy_event() const;
    [[nodiscard]] static BusEvent from_legacy_event(const Event& legacy,
                                                      EventPriority priority = EventPriority::Normal);
};

[[nodiscard]] BusEvent make_bus_event(SupportedEventKind kind,
                                      EventSource source,
                                      EventTimestamp timestamp = EventTimestamp{},
                                      EventPriority priority = EventPriority::Normal,
                                      std::string summary = {},
                                      std::uint64_t correlation_id = 0U);

/**
 * @brief Policy enforced when BoundedEventQueue reaches capacity.
 */
enum class BackpressurePolicy : std::uint8_t {
    RejectNewest = 0U,       ///< Reject incoming event (fail-closed, non-blocking).
    DropLowestPriority = 1U, ///< Evict lowest-priority oldest item if incoming has >= priority.
    DropOldest = 2U,         ///< Evict oldest item regardless of priority.
    BlockUntilSpace = 3U     ///< Wait up to configured timeout for space before failing closed.
};

struct QueueStatistics {
    std::size_t current_depth{0U};
    std::size_t capacity{0U};
    std::size_t high_watermark{0U};
    std::uint64_t enqueued_count{0U};
    std::uint64_t dequeued_count{0U};
    std::uint64_t rejected_count{0U};
    std::uint64_t dropped_backpressure_count{0U};
};

struct PublishResult {
    bool accepted{false};
    bool dropped_existing{false};
    SequenceNumber sequence_number{0U};
    std::string reject_reason{};
};

/**
 * @brief Thread-safe priority-aware bounded event queue with configurable backpressure.
 */
class BoundedEventQueue final {
public:
    explicit BoundedEventQueue(std::size_t capacity = 4096U,
                               BackpressurePolicy policy = BackpressurePolicy::RejectNewest,
                               std::chrono::milliseconds block_timeout = std::chrono::milliseconds(10));

    [[nodiscard]] PublishResult push(BusEvent event);
    [[nodiscard]] bool try_pop(BusEvent& out_event);
    [[nodiscard]] std::size_t drain_up_to(std::size_t max_count, std::vector<BusEvent>& out_events);

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
    [[nodiscard]] bool empty() const noexcept { return size() == 0U; }
    [[nodiscard]] QueueStatistics statistics() const noexcept;

    void clear();
    void notify_shutdown() noexcept;
    void reset_shutdown() noexcept;

private:
    struct QueuedEntry {
        BusEvent event{};
        std::uint64_t arrival_order{0U};
    };

    [[nodiscard]] bool evict_for_backpressure_locked(EventPriority incoming_priority) noexcept;
    [[nodiscard]] bool pop_highest_priority_locked(BusEvent& out_event) noexcept;

    const std::size_t capacity_;
    const BackpressurePolicy policy_;
    const std::chrono::milliseconds block_timeout_;

    mutable std::mutex mutex_{};
    std::condition_variable space_available_cv_{};
    std::array<std::deque<QueuedEntry>, 4U> buckets_{};
    std::size_t total_depth_{0U};
    std::uint64_t next_arrival_order_{1U};
    QueueStatistics stats_{};
    bool shutdown_{false};
};

/**
 * @brief Concrete bounded EventQueue implementation for legacy Event objects.
 */
class BoundedLegacyEventQueue final : public EventQueue {
public:
    explicit BoundedLegacyEventQueue(std::size_t capacity = 4096U,
                                     BackpressurePolicy policy = BackpressurePolicy::RejectNewest);

    [[nodiscard]] bool push(const Event& event) override;
    [[nodiscard]] bool try_pop(Event& out_event) override;
    [[nodiscard]] std::size_t size() const noexcept override;
    [[nodiscard]] std::size_t capacity() const noexcept override;

private:
    BoundedEventQueue inner_;
};

/**
 * @brief Subscription predicate matching topic pattern, event kind, priority, and source.
 */
struct EventFilter {
    std::string topic_pattern{"*"};
    std::optional<SupportedEventKind> kind{};
    EventPriority min_priority{EventPriority::Low};
    std::string source_component{};
    std::function<bool(const BusEvent&)> predicate{};

    [[nodiscard]] bool matches(const BusEvent& event) const;
};

/**
 * @brief Subscriber interface receiving rich BusEvent envelopes.
 */
class IBusSubscriber {
public:
    virtual ~IBusSubscriber() = default;
    virtual void on_bus_event(const BusEvent& event) = 0;
};

/**
 * @brief Callback-based subscriber adapter.
 */
class FunctionSubscriber final : public IBusSubscriber {
public:
    explicit FunctionSubscriber(std::function<void(const BusEvent&)> fn)
        : fn_(std::move(fn)) {}

    void on_bus_event(const BusEvent& event) override {
        if (fn_) {
            fn_(event);
        }
    }

private:
    std::function<void(const BusEvent&)> fn_;
};

class EventBus;

/**
 * @brief RAII subscription handle automatically unsubscribing on destruction.
 */
class ScopedSubscription final : public EventSubscription {
public:
    ScopedSubscription() noexcept = default;
    ScopedSubscription(EventBus* bus, std::uint64_t id) noexcept;
    ~ScopedSubscription() override;

    ScopedSubscription(const ScopedSubscription&) = delete;
    ScopedSubscription& operator=(const ScopedSubscription&) = delete;
    ScopedSubscription(ScopedSubscription&& other) noexcept;
    ScopedSubscription& operator=(ScopedSubscription&& other) noexcept;

    [[nodiscard]] std::uint64_t subscription_id() const noexcept override { return id_; }
    [[nodiscard]] bool is_active() const noexcept override;
    void unsubscribe() noexcept override;

private:
    EventBus* bus_{nullptr};
    std::uint64_t id_{0U};
};

struct EventBusConfig {
    std::size_t queue_capacity{4096U};
    BackpressurePolicy backpressure_policy{BackpressurePolicy::RejectNewest};
    std::chrono::milliseconds block_timeout{10};
    std::size_t max_dispatch_batch{1024U};
};

struct EventBusStatistics {
    std::uint64_t published_count{0U};
    std::uint64_t dispatched_count{0U};
    std::uint64_t delivered_count{0U};
    std::uint64_t rejected_count{0U};
    std::uint64_t dropped_backpressure_count{0U};
    std::size_t active_subscriptions{0U};
    std::size_t queue_depth{0U};
    std::size_t queue_capacity{0U};
    std::size_t queue_high_watermark{0U};
    SequenceNumber last_sequence_number{0U};
};

/**
 * @brief Production thread-safe Event Bus implementing bounded priority queuing,
 *        backpressure, topic/priority filtering, and safe synchronous/async dispatch.
 */
class EventBus final : public EventDispatcher {
public:
    explicit EventBus(EventBusConfig config = EventBusConfig{},
                      const time::TimeProvider* time_provider = nullptr);
    ~EventBus() override;

    EventBus(const EventBus&) = delete;
    EventBus& operator=(const EventBus&) = delete;

    // EventDispatcher compatibility API (thread-safe, non-blocking enqueue)
    bool publish(const Event& event) override;
    [[nodiscard]] std::uint64_t subscribe(EventType type, EventListener& listener) override;
    void unsubscribe(std::uint64_t subscription_id) noexcept override;
    [[nodiscard]] std::size_t dispatch_pending() override;

    // Rich Phase 2.9.2 Publish / Subscribe / Dispatch API
    [[nodiscard]] PublishResult publish_event(BusEvent event);
    [[nodiscard]] std::uint64_t subscribe_filtered(EventFilter filter, IBusSubscriber& subscriber);
    [[nodiscard]] ScopedSubscription subscribe_scoped(EventFilter filter,
                                                      IBusSubscriber& subscriber);
    [[nodiscard]] bool is_subscription_active(std::uint64_t subscription_id) const noexcept;

    [[nodiscard]] std::size_t dispatch_up_to(std::size_t max_events);

    // Optional dedicated dispatcher thread for asynchronous subscribers
    void start_async_dispatcher();
    void stop_async_dispatcher() noexcept;
    [[nodiscard]] bool is_async_running() const noexcept;

    [[nodiscard]] EventBusStatistics statistics() const noexcept;
    [[nodiscard]] SequenceNumber next_sequence_preview() const noexcept;

private:
    struct SubscriptionEntry {
        std::uint64_t id{0U};
        EventFilter filter{};
        IBusSubscriber* bus_subscriber{nullptr};
        EventListener* legacy_listener{nullptr};
        std::uint32_t legacy_code_filter{0U};
        std::string legacy_name_filter{};
        bool is_legacy{false};
        std::atomic<bool> active{true};
    };

    void stamp_event(BusEvent& event);
    void dispatch_single(const BusEvent& event);
    void async_loop();

    const EventBusConfig config_;
    const time::TimeProvider* time_provider_{nullptr};

    BoundedEventQueue queue_;
    std::atomic<SequenceNumber> next_sequence_{1U};

    mutable std::mutex sub_mutex_{};
    std::uint64_t next_sub_id_{1U};
    std::vector<std::shared_ptr<SubscriptionEntry>> subscriptions_{};

    std::atomic<std::uint64_t> published_count_{0U};
    std::atomic<std::uint64_t> dispatched_count_{0U};
    std::atomic<std::uint64_t> delivered_count_{0U};
    std::atomic<std::uint64_t> rejected_count_{0U};
    std::atomic<SequenceNumber> last_sequence_{0U};

    mutable std::mutex dispatch_mutex_{};
    std::condition_variable async_cv_{};
    std::thread async_thread_{};
    std::atomic<bool> async_running_{false};
    bool async_stop_requested_{false};
};

/**
 * @brief Typed publisher bound to an EventBus and fixed EventSource identity.
 */
class EventPublisher final {
public:
    EventPublisher(EventBus& bus, EventSource source) noexcept
        : bus_(bus), source_(std::move(source)) {}

    [[nodiscard]] PublishResult publish(BusEvent event) const;
    [[nodiscard]] PublishResult publish(SupportedEventKind kind,
                                        EventPriority priority = EventPriority::Normal,
                                        std::string summary = {},
                                        std::uint64_t entity_id = 0U,
                                        std::uint64_t correlation_id = 0U,
                                        std::vector<std::pair<std::string, std::string>> attrs = {}) const;

    [[nodiscard]] const EventSource& source() const noexcept { return source_; }

private:
    EventBus& bus_;
    EventSource source_;
};

} // namespace firevision::events

#endif // FIREVISION_EVENTS_EVENT_BUS_HPP
