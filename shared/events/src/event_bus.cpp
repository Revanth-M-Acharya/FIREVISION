#include "firevision/events/event_bus.hpp"

#include <algorithm>
#include <utility>

namespace firevision::events {

namespace {

[[nodiscard]] constexpr std::size_t priority_index(EventPriority p) noexcept {
    switch (p) {
        case EventPriority::Low: return 0U;
        case EventPriority::Normal: return 1U;
        case EventPriority::High: return 2U;
        case EventPriority::Critical: return 3U;
    }
    return 1U;
}

} // namespace

std::optional<SupportedEventKind> parse_supported_event_kind(std::uint32_t code) noexcept {
    switch (code) {
        case 2001U: return SupportedEventKind::OccupantMoved;
        case 2002U: return SupportedEventKind::FirefighterMoved;
        case 2003U: return SupportedEventKind::SensorUpdated;
        case 2004U: return SupportedEventKind::SmokeChanged;
        case 2005U: return SupportedEventKind::FireChanged;
        case 2006U: return SupportedEventKind::HazardChanged;
        case 2007U: return SupportedEventKind::EnvironmentChanged;
        case 2008U: return SupportedEventKind::MissionRequested;
        case 2009U: return SupportedEventKind::MissionCancelled;
        case 2010U: return SupportedEventKind::BuildingUpdated;
        case 2011U: return SupportedEventKind::CheckpointSaved;
        case 2012U: return SupportedEventKind::CheckpointLoaded;
        case 2013U: return SupportedEventKind::ConfigurationChanged;
        case 2014U: return SupportedEventKind::ServiceStarted;
        case 2015U: return SupportedEventKind::ServiceStopped;
        case 2016U: return SupportedEventKind::HealthChanged;
        default: return std::nullopt;
    }
}

EventType make_event_type(SupportedEventKind kind) {
    return EventType{event_code(kind), std::string(to_string(kind))};
}

Event BusEvent::to_legacy_event() const {
    Event ev;
    ev.type = (type.code != 0U || !type.name.empty()) ? type : make_event_type(kind);
    ev.sequence_id = metadata.sequence_number;
    ev.timestamp = metadata.timestamp;
    ev.source_component = metadata.source.component;
    return ev;
}

BusEvent BusEvent::from_legacy_event(const Event& legacy, EventPriority priority) {
    BusEvent ev;
    const auto parsed = parse_supported_event_kind(legacy.type.code);
    ev.kind = parsed.value_or(SupportedEventKind::Custom);
    ev.type = legacy.type;
    ev.metadata.sequence_number = legacy.sequence_id;
    ev.metadata.timestamp = legacy.timestamp;
    ev.metadata.source.component = legacy.source_component;
    ev.metadata.priority = priority;
    if (parsed.has_value()) {
        ev.metadata.topic = Topic{std::string(default_topic(*parsed))};
    } else if (!legacy.type.name.empty()) {
        ev.metadata.topic = Topic{legacy.type.name};
    } else {
        ev.metadata.topic = Topic{"legacy.event"};
    }
    return ev;
}

BusEvent make_bus_event(SupportedEventKind kind,
                        EventSource source,
                        EventTimestamp timestamp,
                        EventPriority priority,
                        std::string summary,
                        std::uint64_t correlation_id) {
    BusEvent ev;
    ev.kind = kind;
    ev.type = make_event_type(kind);
    ev.metadata.timestamp = timestamp;
    ev.metadata.source = std::move(source);
    ev.metadata.topic = Topic{std::string(default_topic(kind))};
    ev.metadata.priority = priority;
    ev.metadata.correlation_id = correlation_id;
    ev.summary = std::move(summary);
    return ev;
}

// ============================================================================
// BoundedEventQueue
// ============================================================================

BoundedEventQueue::BoundedEventQueue(std::size_t capacity,
                                     BackpressurePolicy policy,
                                     std::chrono::milliseconds block_timeout)
    : capacity_(capacity), policy_(policy), block_timeout_(block_timeout) {
    stats_.capacity = capacity_;
}

bool BoundedEventQueue::evict_for_backpressure_locked(EventPriority incoming_priority) noexcept {
    if (total_depth_ == 0U) {
        return false;
    }

    if (policy_ == BackpressurePolicy::DropLowestPriority) {
        const std::size_t in_idx = priority_index(incoming_priority);
        for (std::size_t b = 0U; b <= in_idx; ++b) {
            if (!buckets_[b].empty()) {
                buckets_[b].pop_front();
                --total_depth_;
                ++stats_.dropped_backpressure_count;
                return true;
            }
        }
        return false;
    }

    if (policy_ == BackpressurePolicy::DropOldest) {
        std::size_t best_bucket = 4U;
        std::uint64_t best_order = 0U;
        for (std::size_t b = 0U; b < 4U; ++b) {
            if (!buckets_[b].empty()) {
                const std::uint64_t ord = buckets_[b].front().arrival_order;
                if (best_bucket == 4U || ord < best_order) {
                    best_bucket = b;
                    best_order = ord;
                }
            }
        }
        if (best_bucket < 4U) {
            buckets_[best_bucket].pop_front();
            --total_depth_;
            ++stats_.dropped_backpressure_count;
            return true;
        }
        return false;
    }

    return false;
}

bool BoundedEventQueue::pop_highest_priority_locked(BusEvent& out_event) noexcept {
    for (std::size_t b_rev = 4U; b_rev > 0U; --b_rev) {
        const std::size_t b = b_rev - 1U;
        if (!buckets_[b].empty()) {
            out_event = std::move(buckets_[b].front().event);
            buckets_[b].pop_front();
            --total_depth_;
            stats_.current_depth = total_depth_;
            ++stats_.dequeued_count;
            return true;
        }
    }
    return false;
}

PublishResult BoundedEventQueue::push(BusEvent event) {
    PublishResult res;
    res.sequence_number = event.metadata.sequence_number;

    if (capacity_ == 0U) {
        std::lock_guard<std::mutex> lock(mutex_);
        ++stats_.rejected_count;
        res.accepted = false;
        res.reject_reason = "Queue capacity is zero";
        return res;
    }

    std::unique_lock<std::mutex> lock(mutex_);
    if (shutdown_) {
        ++stats_.rejected_count;
        res.accepted = false;
        res.reject_reason = "Event queue is shut down";
        return res;
    }

    if (total_depth_ >= capacity_) {
        if (policy_ == BackpressurePolicy::BlockUntilSpace) {
            (void)space_available_cv_.wait_for(
                lock, block_timeout_,
                [this]() { return total_depth_ < capacity_ || shutdown_; });
            if (shutdown_) {
                ++stats_.rejected_count;
                res.accepted = false;
                res.reject_reason = "Event queue shut down while blocked";
                return res;
            }
        }

        if (total_depth_ >= capacity_) {
            if (evict_for_backpressure_locked(event.metadata.priority)) {
                res.dropped_existing = true;
            } else {
                ++stats_.rejected_count;
                res.accepted = false;
                res.reject_reason = "Event queue full under backpressure policy";
                return res;
            }
        }
    }

    const std::size_t b = priority_index(event.metadata.priority);
    buckets_[b].push_back(QueuedEntry{std::move(event), next_arrival_order_++});
    ++total_depth_;
    ++stats_.enqueued_count;
    stats_.current_depth = total_depth_;
    if (total_depth_ > stats_.high_watermark) {
        stats_.high_watermark = total_depth_;
    }

    res.accepted = true;
    return res;
}

bool BoundedEventQueue::try_pop(BusEvent& out_event) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!pop_highest_priority_locked(out_event)) {
        return false;
    }
    space_available_cv_.notify_one();
    return true;
}

std::size_t BoundedEventQueue::drain_up_to(std::size_t max_count, std::vector<BusEvent>& out_events) {
    out_events.clear();
    if (max_count == 0U) {
        return 0U;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    const std::size_t target = std::min(max_count, total_depth_);
    out_events.reserve(target);
    for (std::size_t i = 0U; i < target; ++i) {
        BusEvent ev;
        if (!pop_highest_priority_locked(ev)) {
            break;
        }
        out_events.push_back(std::move(ev));
    }
    if (!out_events.empty()) {
        space_available_cv_.notify_all();
    }
    return out_events.size();
}

std::size_t BoundedEventQueue::size() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return total_depth_;
}

QueueStatistics BoundedEventQueue::statistics() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return stats_;
}

void BoundedEventQueue::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& bucket : buckets_) {
        bucket.clear();
    }
    total_depth_ = 0U;
    stats_.current_depth = 0U;
    space_available_cv_.notify_all();
}

void BoundedEventQueue::notify_shutdown() noexcept {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        shutdown_ = true;
    }
    space_available_cv_.notify_all();
}

void BoundedEventQueue::reset_shutdown() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    shutdown_ = false;
}

// ============================================================================
// BoundedLegacyEventQueue
// ============================================================================

BoundedLegacyEventQueue::BoundedLegacyEventQueue(std::size_t capacity, BackpressurePolicy policy)
    : inner_(capacity, policy) {}

bool BoundedLegacyEventQueue::push(const Event& event) {
    return inner_.push(BusEvent::from_legacy_event(event)).accepted;
}

bool BoundedLegacyEventQueue::try_pop(Event& out_event) {
    BusEvent bev;
    if (!inner_.try_pop(bev)) {
        return false;
    }
    out_event = bev.to_legacy_event();
    return true;
}

std::size_t BoundedLegacyEventQueue::size() const noexcept {
    return inner_.size();
}

std::size_t BoundedLegacyEventQueue::capacity() const noexcept {
    return inner_.capacity();
}

// ============================================================================
// EventFilter & ScopedSubscription
// ============================================================================

bool EventFilter::matches(const BusEvent& event) const {
    if (priority_index(event.metadata.priority) < priority_index(min_priority)) {
        return false;
    }
    if (kind.has_value() && event.kind != *kind) {
        return false;
    }
    if (!source_component.empty() && event.metadata.source.component != source_component) {
        return false;
    }
    if (!event.metadata.topic.matches_pattern(topic_pattern)) {
        return false;
    }
    if (predicate && !predicate(event)) {
        return false;
    }
    return true;
}

ScopedSubscription::ScopedSubscription(EventBus* bus, std::uint64_t id) noexcept
    : bus_(bus), id_(id) {}

ScopedSubscription::~ScopedSubscription() {
    unsubscribe();
}

ScopedSubscription::ScopedSubscription(ScopedSubscription&& other) noexcept
    : bus_(other.bus_), id_(other.id_) {
    other.bus_ = nullptr;
    other.id_ = 0U;
}

ScopedSubscription& ScopedSubscription::operator=(ScopedSubscription&& other) noexcept {
    if (this != &other) {
        unsubscribe();
        bus_ = other.bus_;
        id_ = other.id_;
        other.bus_ = nullptr;
        other.id_ = 0U;
    }
    return *this;
}

bool ScopedSubscription::is_active() const noexcept {
    return bus_ != nullptr && id_ != 0U && bus_->is_subscription_active(id_);
}

void ScopedSubscription::unsubscribe() noexcept {
    if (bus_ != nullptr && id_ != 0U) {
        bus_->unsubscribe(id_);
    }
    bus_ = nullptr;
    id_ = 0U;
}

// ============================================================================
// EventBus
// ============================================================================

EventBus::EventBus(EventBusConfig config, const time::TimeProvider* time_provider)
    : config_(config),
      time_provider_(time_provider),
      queue_(config.queue_capacity, config.backpressure_policy, config.block_timeout) {}

EventBus::~EventBus() {
    stop_async_dispatcher();
}

void EventBus::stamp_event(BusEvent& event) {
    if (event.metadata.sequence_number == 0U) {
        event.metadata.sequence_number = next_sequence_.fetch_add(1ULL, std::memory_order_relaxed);
    }
    if (event.metadata.timestamp.nanoseconds() == 0U && time_provider_ != nullptr) {
        event.metadata.timestamp = time_provider_->system_clock().now();
    }
    if (event.metadata.topic.empty()) {
        event.metadata.topic = Topic{std::string(default_topic(event.kind))};
    }
    if (event.type.code == 0U && event.type.name.empty() &&
        event.kind != SupportedEventKind::Custom) {
        event.type = make_event_type(event.kind);
    }
}

PublishResult EventBus::publish_event(BusEvent event) {
    stamp_event(event);
    const PublishResult res = queue_.push(std::move(event));
    if (res.accepted) {
        published_count_.fetch_add(1ULL, std::memory_order_relaxed);
        SequenceNumber prev = last_sequence_.load(std::memory_order_relaxed);
        while (res.sequence_number > prev &&
               !last_sequence_.compare_exchange_weak(
                   prev, res.sequence_number, std::memory_order_relaxed)) {
        }
        {
            std::lock_guard<std::mutex> lock(dispatch_mutex_);
            async_cv_.notify_one();
        }
    } else {
        rejected_count_.fetch_add(1ULL, std::memory_order_relaxed);
    }
    return res;
}

bool EventBus::publish(const Event& event) {
    return publish_event(BusEvent::from_legacy_event(event)).accepted;
}

std::uint64_t EventBus::subscribe(EventType type, EventListener& listener) {
    std::lock_guard<std::mutex> lock(sub_mutex_);
    auto entry = std::make_shared<SubscriptionEntry>();
    entry->id = next_sub_id_++;
    entry->legacy_listener = &listener;
    entry->legacy_code_filter = type.code;
    entry->legacy_name_filter = type.name;
    entry->is_legacy = true;
    subscriptions_.push_back(entry);
    return entry->id;
}

std::uint64_t EventBus::subscribe_filtered(EventFilter filter, IBusSubscriber& subscriber) {
    std::lock_guard<std::mutex> lock(sub_mutex_);
    auto entry = std::make_shared<SubscriptionEntry>();
    entry->id = next_sub_id_++;
    entry->filter = std::move(filter);
    entry->bus_subscriber = &subscriber;
    entry->is_legacy = false;
    subscriptions_.push_back(entry);
    return entry->id;
}

ScopedSubscription EventBus::subscribe_scoped(EventFilter filter, IBusSubscriber& subscriber) {
    return ScopedSubscription(this, subscribe_filtered(std::move(filter), subscriber));
}

void EventBus::unsubscribe(std::uint64_t subscription_id) noexcept {
    if (subscription_id == 0U) {
        return;
    }
    std::lock_guard<std::mutex> lock(sub_mutex_);
    for (auto it = subscriptions_.begin(); it != subscriptions_.end();) {
        if ((*it)->id == subscription_id) {
            (*it)->active.store(false, std::memory_order_release);
            it = subscriptions_.erase(it);
        } else {
            ++it;
        }
    }
}

bool EventBus::is_subscription_active(std::uint64_t subscription_id) const noexcept {
    if (subscription_id == 0U) {
        return false;
    }
    std::lock_guard<std::mutex> lock(sub_mutex_);
    for (const auto& entry : subscriptions_) {
        if (entry->id == subscription_id) {
            return entry->active.load(std::memory_order_acquire);
        }
    }
    return false;
}

void EventBus::dispatch_single(const BusEvent& event) {
    std::vector<std::shared_ptr<SubscriptionEntry>> snapshot;
    {
        std::lock_guard<std::mutex> lock(sub_mutex_);
        snapshot = subscriptions_;
    }

    Event legacy_cache;
    bool legacy_built = false;

    for (const auto& entry : snapshot) {
        if (!entry->active.load(std::memory_order_acquire)) {
            continue;
        }
        if (entry->is_legacy) {
            const bool wildcard =
                (entry->legacy_code_filter == 0U && entry->legacy_name_filter.empty());
            const bool code_match =
                (entry->legacy_code_filter != 0U && event.type.code == entry->legacy_code_filter);
            const bool name_match =
                (entry->legacy_code_filter == 0U && !entry->legacy_name_filter.empty() &&
                 event.type.name == entry->legacy_name_filter);
            if (!wildcard && !code_match && !name_match) {
                continue;
            }
            if (!legacy_built) {
                legacy_cache = event.to_legacy_event();
                legacy_built = true;
            }
            if (entry->legacy_listener != nullptr &&
                entry->active.load(std::memory_order_acquire)) {
                entry->legacy_listener->on_event(legacy_cache);
                delivered_count_.fetch_add(1ULL, std::memory_order_relaxed);
            }
        } else {
            if (!entry->filter.matches(event)) {
                continue;
            }
            if (entry->bus_subscriber != nullptr &&
                entry->active.load(std::memory_order_acquire)) {
                entry->bus_subscriber->on_bus_event(event);
                delivered_count_.fetch_add(1ULL, std::memory_order_relaxed);
            }
        }
    }
}

std::size_t EventBus::dispatch_up_to(std::size_t max_events) {
    if (max_events == 0U) {
        return 0U;
    }
    std::vector<BusEvent> batch;
    const std::size_t count = queue_.drain_up_to(max_events, batch);
    for (const auto& ev : batch) {
        dispatch_single(ev);
        dispatched_count_.fetch_add(1ULL, std::memory_order_relaxed);
    }
    return count;
}

std::size_t EventBus::dispatch_pending() {
    const std::size_t pending = queue_.size();
    if (pending == 0U) {
        return 0U;
    }
    const std::size_t batch_limit = std::max<std::size_t>(1U, config_.max_dispatch_batch);
    std::size_t total = 0U;
    while (total < pending) {
        const std::size_t step = std::min(batch_limit, pending - total);
        const std::size_t n = dispatch_up_to(step);
        if (n == 0U) {
            break;
        }
        total += n;
    }
    return total;
}

void EventBus::async_loop() {
    std::vector<BusEvent> batch;
    const std::size_t batch_limit = std::max<std::size_t>(1U, config_.max_dispatch_batch);
    while (true) {
        {
            std::unique_lock<std::mutex> lock(dispatch_mutex_);
            async_cv_.wait(lock, [this]() {
                return async_stop_requested_ || !queue_.empty();
            });
            if (async_stop_requested_ && queue_.empty()) {
                break;
            }
        }
        (void)queue_.drain_up_to(batch_limit, batch);
        for (const auto& ev : batch) {
            dispatch_single(ev);
            dispatched_count_.fetch_add(1ULL, std::memory_order_relaxed);
        }
    }
    async_running_.store(false, std::memory_order_release);
}

void EventBus::start_async_dispatcher() {
    std::lock_guard<std::mutex> lock(dispatch_mutex_);
    if (async_running_.load(std::memory_order_acquire) || async_thread_.joinable()) {
        return;
    }
    queue_.reset_shutdown();
    async_stop_requested_ = false;
    async_running_.store(true, std::memory_order_release);
    async_thread_ = std::thread(&EventBus::async_loop, this);
}

void EventBus::stop_async_dispatcher() noexcept {
    queue_.notify_shutdown();
    {
        std::lock_guard<std::mutex> lock(dispatch_mutex_);
        async_stop_requested_ = true;
    }
    async_cv_.notify_all();
    if (async_thread_.joinable()) {
        async_thread_.join();
    }
    async_running_.store(false, std::memory_order_release);
}

bool EventBus::is_async_running() const noexcept {
    return async_running_.load(std::memory_order_acquire);
}

EventBusStatistics EventBus::statistics() const noexcept {
    const QueueStatistics qs = queue_.statistics();
    std::size_t sub_count = 0U;
    {
        std::lock_guard<std::mutex> lock(sub_mutex_);
        sub_count = subscriptions_.size();
    }
    EventBusStatistics out;
    out.published_count = published_count_.load(std::memory_order_relaxed);
    out.dispatched_count = dispatched_count_.load(std::memory_order_relaxed);
    out.delivered_count = delivered_count_.load(std::memory_order_relaxed);
    out.rejected_count = rejected_count_.load(std::memory_order_relaxed);
    out.dropped_backpressure_count = qs.dropped_backpressure_count;
    out.active_subscriptions = sub_count;
    out.queue_depth = qs.current_depth;
    out.queue_capacity = qs.capacity;
    out.queue_high_watermark = qs.high_watermark;
    out.last_sequence_number = last_sequence_.load(std::memory_order_relaxed);
    return out;
}

SequenceNumber EventBus::next_sequence_preview() const noexcept {
    return next_sequence_.load(std::memory_order_relaxed);
}

// ============================================================================
// EventPublisher
// ============================================================================

PublishResult EventPublisher::publish(BusEvent event) const {
    if (event.metadata.source.component.empty()) {
        event.metadata.source = source_;
    }
    return bus_.publish_event(std::move(event));
}

PublishResult EventPublisher::publish(
    SupportedEventKind kind,
    EventPriority priority,
    std::string summary,
    std::uint64_t entity_id,
    std::uint64_t correlation_id,
    std::vector<std::pair<std::string, std::string>> attrs) const {
    EventSource src = source_;
    if (entity_id != 0U) {
        src.entity_id = entity_id;
    }
    BusEvent ev = make_bus_event(kind, std::move(src), EventTimestamp{}, priority,
                                 std::move(summary), correlation_id);
    ev.metadata.attributes = std::move(attrs);
    return bus_.publish_event(std::move(ev));
}

} // namespace firevision::events
