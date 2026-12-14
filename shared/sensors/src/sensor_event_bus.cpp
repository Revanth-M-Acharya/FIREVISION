#include "firevision/sensors/sensor_event_bus.hpp"

#include <algorithm>
#include <utility>

namespace firevision::sensors {

namespace {

class CallbackSubscriberAdapter final : public ISensorBusSubscriber {
public:
    CallbackSubscriberAdapter(std::string name,
                              std::function<DeliveryAck(const SensorEvent&)> cb)
        : name_(std::move(name)), cb_(std::move(cb)) {}

    [[nodiscard]] std::string subscriber_name() const override { return name_; }

    [[nodiscard]] DeliveryAck on_sensor_event(const SensorEvent& event) override {
        if (!cb_) {
            return DeliveryAck{event.event_id, name_, true, "ok"};
        }
        return cb_(event);
    }

private:
    std::string name_;
    std::function<DeliveryAck(const SensorEvent&)> cb_;
};

class DigitalTwinSubscriberAdapter final : public ISensorBusSubscriber {
public:
    explicit DigitalTwinSubscriberAdapter(IDigitalTwinSink* sink) : sink_(sink) {}

    [[nodiscard]] std::string subscriber_name() const override {
        return sink_ != nullptr ? sink_->sink_name() : std::string("null-twin-sink");
    }

    [[nodiscard]] DeliveryAck on_sensor_event(const SensorEvent& event) override {
        if (sink_ == nullptr) {
            return DeliveryAck{event.event_id, "null-twin-sink", false, "null sink"};
        }
        const core::Status st = sink_->on_twin_sensor_event(event);
        return DeliveryAck{event.event_id, sink_->sink_name(), st.ok(), st.message};
    }

private:
    IDigitalTwinSink* sink_;
};

std::size_t bucket_index(events::EventPriority prio) noexcept {
    switch (prio) {
        case events::EventPriority::Critical: return 3U;
        case events::EventPriority::High: return 2U;
        case events::EventPriority::Normal: return 1U;
        case events::EventPriority::Low: return 0U;
    }
    return 1U;
}

bool match_replay_query(const SensorReplayQuery& q, const SensorEvent& ev) {
    if (q.from_time.has_value() && ev.event_time < *q.from_time) {
        return false;
    }
    if (q.to_time.has_value() && *q.to_time < ev.event_time) {
        return false;
    }
    if (q.from_sequence > 0U && ev.sequence < q.from_sequence) {
        return false;
    }
    if (q.to_sequence > 0U && ev.sequence > q.to_sequence) {
        return false;
    }
    return q.filter.matches(ev);
}

events::EventPriority compute_sample_priority(const UniversalSensorDescriptor& d,
                                              const SensorSample& sample) noexcept {
    if (sample.quality == SensorDataQuality::OutOfRange ||
        sample.quality == SensorDataQuality::CalibrationExpired) {
        return events::EventPriority::High;
    }
    if (d.capabilities.safety_critical && sample.payload_kind == SensorPayloadKind::BinaryState &&
        sample.binary_state &&
        (d.type == UniversalSensorType::FireAlarm || d.type == UniversalSensorType::Flame ||
         d.type == UniversalSensorType::ManualSwitch || d.type == UniversalSensorType::Sprinkler)) {
        return events::EventPriority::Critical;
    }
    if (d.capabilities.safety_critical) {
        return events::EventPriority::High;
    }
    return events::EventPriority::Normal;
}

} // namespace

ScopedSensorSubscription::ScopedSensorSubscription(SensorEventBus* bus,
                                                   std::uint64_t subscription_id) noexcept
    : bus_(bus), id_(subscription_id) {}

ScopedSensorSubscription::~ScopedSensorSubscription() {
    unsubscribe();
}

ScopedSensorSubscription::ScopedSensorSubscription(ScopedSensorSubscription&& other) noexcept
    : bus_(other.bus_), id_(other.id_) {
    other.bus_ = nullptr;
    other.id_ = 0U;
}

ScopedSensorSubscription& ScopedSensorSubscription::operator=(
    ScopedSensorSubscription&& other) noexcept {
    if (this != &other) {
        unsubscribe();
        bus_ = other.bus_;
        id_ = other.id_;
        other.bus_ = nullptr;
        other.id_ = 0U;
    }
    return *this;
}

bool ScopedSensorSubscription::is_active() const noexcept {
    return bus_ != nullptr && id_ != 0U;
}

void ScopedSensorSubscription::unsubscribe() noexcept {
    if (bus_ != nullptr && id_ != 0U) {
        bus_->unsubscribe(id_);
    }
    bus_ = nullptr;
    id_ = 0U;
}

SensorEventBus::SensorEventBus(SensorEventBusConfig config,
                               const time::TimeProvider* time_provider)
    : config_(std::move(config)),
      time_provider_(time_provider != nullptr ? time_provider : &default_time_) {
    if (config_.queue_capacity == 0U) {
        config_.queue_capacity = 1U;
    }
    if (config_.max_dispatch_batch == 0U) {
        config_.max_dispatch_batch = 1U;
    }
}

SensorEventBus::~SensorEventBus() {
    stop_async();
}

time::Timestamp SensorEventBus::current_timestamp() const noexcept {
    return time_provider_->steady_clock().now();
}

void SensorEventBus::insert_queue_locked(SensorEvent event) {
    const std::size_t idx = bucket_index(event.priority);
    QueuedEntry entry{std::move(event), next_arrival_++};
    auto& bucket = buckets_[idx];

    if (!config_.timestamp_ordered) {
        bucket.push_back(std::move(entry));
    } else {
        // Maintain ascending (event_time, sequence, arrival_order) within each priority tier.
        auto pos = std::upper_bound(
            bucket.begin(), bucket.end(), entry,
            [](const QueuedEntry& a, const QueuedEntry& b) {
                if (a.event.event_time.nanoseconds() != b.event.event_time.nanoseconds()) {
                    return a.event.event_time.nanoseconds() < b.event.event_time.nanoseconds();
                }
                if (a.event.sequence != b.event.sequence) {
                    return a.event.sequence < b.event.sequence;
                }
                return a.arrival_order < b.arrival_order;
            });
        bucket.insert(pos, std::move(entry));
    }
    ++queue_depth_;
    if (queue_depth_ > queue_hwm_) {
        queue_hwm_ = queue_depth_;
    }
}

bool SensorEventBus::evict_locked(events::EventPriority incoming_priority) noexcept {
    if (config_.backpressure_policy == events::BackpressurePolicy::DropOldest) {
        for (std::size_t p = 0U; p < buckets_.size(); ++p) {
            if (!buckets_[p].empty()) {
                buckets_[p].erase(buckets_[p].begin());
                --queue_depth_;
                dropped_bp_.fetch_add(1U, std::memory_order_relaxed);
                return true;
            }
        }
        return false;
    }

    if (config_.backpressure_policy == events::BackpressurePolicy::DropLowestPriority) {
        const std::size_t inc = bucket_index(incoming_priority);
        for (std::size_t p = 0U; p <= inc; ++p) {
            if (!buckets_[p].empty()) {
                buckets_[p].erase(buckets_[p].begin());
                --queue_depth_;
                dropped_bp_.fetch_add(1U, std::memory_order_relaxed);
                return true;
            }
        }
        return false;
    }

    return false;
}

void SensorEventBus::pop_next_into_locked(std::vector<SensorEvent>& out) {
    for (int p = 3; p >= 0; --p) {
        auto& bucket = buckets_[static_cast<std::size_t>(p)];
        if (!bucket.empty()) {
            out.push_back(std::move(bucket.front().event));
            bucket.erase(bucket.begin());
            --queue_depth_;
            return;
        }
    }
}

void SensorEventBus::record_journal_locked(const SensorEvent& event) {
    if (config_.replay_journal_capacity == 0U) {
        return;
    }
    if (journal_.size() >= config_.replay_journal_capacity) {
        journal_.pop_front();
    }
    journal_.push_back(event);
}

void SensorEventBus::push_dead_letter_locked(SensorEvent event) {
    if (config_.dead_letter_capacity == 0U) {
        return;
    }
    if (dead_letters_.size() >= config_.dead_letter_capacity) {
        dead_letters_.pop_front();
    }
    dead_letters_.push_back(std::move(event));
    dead_lettered_.fetch_add(1U, std::memory_order_relaxed);
}

SensorPublishStatus SensorEventBus::publish(SensorEvent event) {
    if (event.event_id == 0U) {
        event.event_id = next_event_id_.fetch_add(1U, std::memory_order_relaxed);
    }
    if (event.sequence == 0U) {
        event.sequence = event.event_id;
    }
    if (event.topic.empty()) {
        event.topic = make_sensor_topic(event.sensor_type, event.kind);
    }
    if (event.publish_time.nanoseconds() == 0U) {
        event.publish_time = current_timestamp();
    }
    if (event.event_time.nanoseconds() == 0U) {
        event.event_time = event.publish_time;
    }

    bool dropped_existing = false;
    {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        if (queue_shutdown_) {
            rejected_bp_.fetch_add(1U, std::memory_order_relaxed);
            return SensorPublishStatus{false, false, event.event_id, event.sequence,
                                       "SensorEventBus shutting down"};
        }

        if (queue_depth_ >= config_.queue_capacity) {
            if (config_.backpressure_policy == events::BackpressurePolicy::BlockUntilSpace) {
                (void)queue_cv_.wait_for(lock, config_.block_timeout, [this]() {
                    return queue_shutdown_ || queue_depth_ < config_.queue_capacity;
                });
            }
            if (queue_depth_ >= config_.queue_capacity) {
                if (!evict_locked(event.priority)) {
                    rejected_bp_.fetch_add(1U, std::memory_order_relaxed);
                    return SensorPublishStatus{false, false, event.event_id, event.sequence,
                                               "Queue full under backpressure policy"};
                }
                dropped_existing = true;
            }
        }

        insert_queue_locked(event);
    }

    if (event.retry_count == 0U) {
        std::lock_guard<std::mutex> jlock(journal_mutex_);
        record_journal_locked(event);
    }

    published_.fetch_add(1U, std::memory_order_relaxed);
    queue_cv_.notify_one();

    // Forward matching routes cleanly if IPC transport attached (outside queue lock).
    forward_routes(event);

    return SensorPublishStatus{true, dropped_existing, event.event_id, event.sequence, {}};
}

std::uint64_t SensorEventBus::subscribe(SensorEventFilter filter,
                                        ISensorBusSubscriber* subscriber) {
    if (subscriber == nullptr) {
        return 0U;
    }
    const std::uint64_t id = next_sub_id_.fetch_add(1U, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(sub_mutex_);
    subscribers_.push_back(SubscriptionEntry{id, std::move(filter), subscriber, nullptr, true});
    return id;
}

ScopedSensorSubscription SensorEventBus::subscribe_scoped(SensorEventFilter filter,
                                                          ISensorBusSubscriber* subscriber) {
    return ScopedSensorSubscription(this, subscribe(std::move(filter), subscriber));
}

ScopedSensorSubscription SensorEventBus::subscribe_fn(
    std::string name,
    SensorEventFilter filter,
    std::function<DeliveryAck(const SensorEvent&)> callback) {
    auto owned =
        std::make_shared<CallbackSubscriberAdapter>(std::move(name), std::move(callback));
    const std::uint64_t id = next_sub_id_.fetch_add(1U, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(sub_mutex_);
        subscribers_.push_back(
            SubscriptionEntry{id, std::move(filter), owned.get(), std::move(owned), true});
    }
    return ScopedSensorSubscription(this, id);
}

ScopedSensorSubscription SensorEventBus::attach_digital_twin(IDigitalTwinSink* twin_sink,
                                                             SensorEventFilter filter) {
    if (twin_sink == nullptr) {
        return ScopedSensorSubscription{};
    }
    auto owned = std::make_shared<DigitalTwinSubscriberAdapter>(twin_sink);
    const std::uint64_t id = next_sub_id_.fetch_add(1U, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(sub_mutex_);
        subscribers_.push_back(
            SubscriptionEntry{id, std::move(filter), owned.get(), std::move(owned), true});
    }
    return ScopedSensorSubscription(this, id);
}

void SensorEventBus::unsubscribe(std::uint64_t subscription_id) noexcept {
    std::lock_guard<std::mutex> lock(sub_mutex_);
    subscribers_.erase(
        std::remove_if(subscribers_.begin(), subscribers_.end(),
                       [subscription_id](const SubscriptionEntry& entry) {
                           return entry.id == subscription_id;
                       }),
        subscribers_.end());
}

core::Status SensorEventBus::add_route(SensorRouteRule rule) {
    if (rule.rule_id.empty() || (rule.forward_over_ipc && rule.ipc_endpoint.empty())) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "SensorRouteRule requires non-empty rule_id and endpoint");
    }
    std::lock_guard<std::mutex> lock(route_mutex_);
    routes_.push_back(std::move(rule));
    return core::Status::success();
}

void SensorEventBus::clear_routes() {
    std::lock_guard<std::mutex> lock(route_mutex_);
    routes_.clear();
}

void SensorEventBus::set_ipc_transport(ISensorIpcTransport* transport) {
    std::lock_guard<std::mutex> lock(route_mutex_);
    ipc_transport_ = transport;
}

void SensorEventBus::forward_routes(const SensorEvent& event) {
    ISensorIpcTransport* transport = nullptr;
    std::vector<SensorRouteRule> matched;
    {
        std::lock_guard<std::mutex> lock(route_mutex_);
        transport = ipc_transport_;
        if (transport == nullptr || routes_.empty()) {
            return;
        }
        for (const auto& rule : routes_) {
            if (rule.forward_over_ipc && rule.filter.matches(event)) {
                matched.push_back(rule);
            }
        }
    }
    if (transport == nullptr || matched.empty()) {
        return;
    }
    for (const auto& rule : matched) {
        SensorEvent routed = event;
        if (rule.priority_override.has_value()) {
            routed.priority = *rule.priority_override;
        }
        const std::vector<std::uint8_t> frame = SensorEventCodec::serialize(routed);
        const core::Status st = transport->send_frame(rule.ipc_endpoint, frame);
        if (st.ok()) {
            ipc_forwarded_.fetch_add(1U, std::memory_order_relaxed);
        } else {
            ipc_errors_.fetch_add(1U, std::memory_order_relaxed);
        }
    }
}

std::size_t SensorEventBus::pump_ipc(std::size_t max_frames) {
    ISensorIpcTransport* transport = nullptr;
    {
        std::lock_guard<std::mutex> lock(route_mutex_);
        transport = ipc_transport_;
    }
    if (transport == nullptr || max_frames == 0U) {
        return 0U;
    }

    std::size_t processed = 0U;
    std::string endpoint;
    std::vector<std::uint8_t> frame;
    while (processed < max_frames && transport->try_receive_frame(endpoint, frame)) {
        const auto decoded = SensorEventCodec::deserialize(frame);
        if (!decoded.ok()) {
            ipc_errors_.fetch_add(1U, std::memory_order_relaxed);
            continue;
        }
        SensorEvent ev = decoded.value();
        // Publish directly into local queue & journal without re-forwarding over IPC.
        bool dropped = false;
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            if (queue_depth_ >= config_.queue_capacity) {
                dropped = !evict_locked(ev.priority);
            }
            if (!dropped) {
                insert_queue_locked(ev);
            }
        }
        if (dropped) {
            rejected_bp_.fetch_add(1U, std::memory_order_relaxed);
        } else {
            {
                std::lock_guard<std::mutex> jlock(journal_mutex_);
                record_journal_locked(ev);
            }
            published_.fetch_add(1U, std::memory_order_relaxed);
            ipc_ingested_.fetch_add(1U, std::memory_order_relaxed);
            queue_cv_.notify_one();
        }
        ++processed;
    }
    return processed;
}

void SensorEventBus::deliver_event(SensorEvent event) {
    std::vector<SubscriptionEntry> targets;
    {
        std::lock_guard<std::mutex> lock(sub_mutex_);
        targets.reserve(subscribers_.size());
        for (const auto& entry : subscribers_) {
            if (entry.active && entry.external_sub != nullptr && entry.filter.matches(event)) {
                targets.push_back(entry);
            }
        }
    }

    bool any_nack = false;
    for (const auto& entry : targets) {
        const DeliveryAck ack = entry.external_sub->on_sensor_event(event);
        delivered_.fetch_add(1U, std::memory_order_relaxed);
        if (ack.accepted) {
            acked_.fetch_add(1U, std::memory_order_relaxed);
        } else {
            nacked_.fetch_add(1U, std::memory_order_relaxed);
            any_nack = true;
        }
    }

    if (any_nack && event.requires_ack) {
        if (event.retry_count < config_.max_retries) {
            ++event.retry_count;
            retried_.fetch_add(1U, std::memory_order_relaxed);
            {
                std::lock_guard<std::mutex> lock(queue_mutex_);
                if (queue_depth_ < config_.queue_capacity || evict_locked(event.priority)) {
                    insert_queue_locked(std::move(event));
                } else {
                    std::lock_guard<std::mutex> dlock(journal_mutex_);
                    push_dead_letter_locked(std::move(event));
                }
            }
            queue_cv_.notify_one();
        } else {
            std::lock_guard<std::mutex> dlock(journal_mutex_);
            push_dead_letter_locked(std::move(event));
        }
    }

    const time::Timestamp done_ts = current_timestamp();
    const std::int64_t lat_raw = done_ts.elapsed_since(event.publish_time).nanoseconds();
    const std::uint64_t lat_ns = lat_raw > 0 ? static_cast<std::uint64_t>(lat_raw) : 0ULL;
    {
        std::lock_guard<std::mutex> llock(latency_mutex_);
        const std::uint64_t d_count = dispatched_.fetch_add(1U, std::memory_order_relaxed) + 1U;
        if (d_count == 1U || lat_ns < min_latency_ns_) {
            min_latency_ns_ = lat_ns;
        }
        if (lat_ns > max_latency_ns_) {
            max_latency_ns_ = lat_ns;
        }
        total_latency_ns_ += lat_ns;
    }
}

std::size_t SensorEventBus::dispatch_up_to(std::size_t max_events) {
    std::size_t count = 0U;
    while (count < max_events) {
        std::vector<SensorEvent> ready;
        ready.reserve(1U);
        {
            std::lock_guard<std::mutex> lock(queue_mutex_);
            pop_next_into_locked(ready);
        }
        if (ready.empty()) {
            break;
        }
        queue_cv_.notify_all();
        deliver_event(std::move(ready.front()));
        ++count;
    }
    return count;
}

std::size_t SensorEventBus::dispatch_pending() {
    return dispatch_up_to(config_.max_dispatch_batch);
}

void SensorEventBus::start_async() {
    bool expected = false;
    if (!async_running_.compare_exchange_strong(expected, true)) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        queue_shutdown_ = false;
    }
    async_thread_ = std::thread([this]() {
        while (async_running_.load(std::memory_order_acquire)) {
            std::vector<SensorEvent> ready;
            ready.reserve(1U);
            {
                std::unique_lock<std::mutex> lock(queue_mutex_);
                queue_cv_.wait(lock, [this]() {
                    return !async_running_.load(std::memory_order_acquire) ||
                           queue_shutdown_ || queue_depth_ > 0U;
                });
                if (!async_running_.load(std::memory_order_acquire) && queue_depth_ == 0U) {
                    break;
                }
                pop_next_into_locked(ready);
            }
            if (!ready.empty()) {
                queue_cv_.notify_all();
                deliver_event(std::move(ready.front()));
            }
        }
    });
}

void SensorEventBus::stop_async() noexcept {
    async_running_.store(false, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        queue_shutdown_ = true;
    }
    queue_cv_.notify_all();
    if (async_thread_.joinable()) {
        async_thread_.join();
    }
}

bool SensorEventBus::is_async_running() const noexcept {
    return async_running_.load(std::memory_order_acquire);
}

std::size_t SensorEventBus::replay(const SensorReplayQuery& query,
                                   ISensorBusSubscriber* target) const {
    if (target == nullptr) {
        return 0U;
    }
    std::vector<SensorEvent> matched;
    {
        std::lock_guard<std::mutex> lock(journal_mutex_);
        for (const auto& ev : journal_) {
            if (match_replay_query(query, ev)) {
                matched.push_back(ev);
                if (query.max_events > 0U && matched.size() >= query.max_events) {
                    break;
                }
            }
        }
    }
    std::size_t count = 0U;
    for (const auto& ev : matched) {
        const DeliveryAck ack = target->on_sensor_event(ev);
        if (ack.accepted) {
            ++count;
        }
    }
    return count;
}

std::size_t SensorEventBus::replay_to_bus(const SensorReplayQuery& query) {
    std::vector<SensorEvent> matched;
    {
        std::lock_guard<std::mutex> lock(journal_mutex_);
        for (const auto& ev : journal_) {
            if (match_replay_query(query, ev)) {
                matched.push_back(ev);
                if (query.max_events > 0U && matched.size() >= query.max_events) {
                    break;
                }
            }
        }
    }
    std::size_t count = 0U;
    for (auto ev : matched) {
        ev.retry_count = 0U;
        {
            std::lock_guard<std::mutex> qlock(queue_mutex_);
            if (queue_depth_ >= config_.queue_capacity && !evict_locked(ev.priority)) {
                break;
            }
            insert_queue_locked(std::move(ev));
        }
        ++count;
        replayed_.fetch_add(1U, std::memory_order_relaxed);
    }
    if (count > 0U) {
        queue_cv_.notify_all();
    }
    return count;
}

std::vector<SensorEvent> SensorEventBus::replay_journal_snapshot() const {
    std::lock_guard<std::mutex> lock(journal_mutex_);
    return std::vector<SensorEvent>(journal_.begin(), journal_.end());
}

std::vector<SensorEvent> SensorEventBus::dead_letter_events() const {
    std::lock_guard<std::mutex> lock(journal_mutex_);
    return std::vector<SensorEvent>(dead_letters_.begin(), dead_letters_.end());
}

void SensorEventBus::clear_dead_letters() {
    std::lock_guard<std::mutex> lock(journal_mutex_);
    dead_letters_.clear();
}

SensorEventBusMetrics SensorEventBus::metrics() const noexcept {
    SensorEventBusMetrics m;
    m.published = published_.load(std::memory_order_relaxed);
    m.dispatched = dispatched_.load(std::memory_order_relaxed);
    m.delivered = delivered_.load(std::memory_order_relaxed);
    m.acked = acked_.load(std::memory_order_relaxed);
    m.nacked = nacked_.load(std::memory_order_relaxed);
    m.retried = retried_.load(std::memory_order_relaxed);
    m.dead_lettered = dead_lettered_.load(std::memory_order_relaxed);
    m.rejected_backpressure = rejected_bp_.load(std::memory_order_relaxed);
    m.dropped_backpressure = dropped_bp_.load(std::memory_order_relaxed);
    m.ipc_forwarded = ipc_forwarded_.load(std::memory_order_relaxed);
    m.ipc_ingested = ipc_ingested_.load(std::memory_order_relaxed);
    m.ipc_errors = ipc_errors_.load(std::memory_order_relaxed);
    m.replayed = replayed_.load(std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> llock(latency_mutex_);
        m.min_latency_ns = min_latency_ns_;
        m.max_latency_ns = max_latency_ns_;
        m.total_latency_ns = total_latency_ns_;
    }
    {
        std::lock_guard<std::mutex> qlock(queue_mutex_);
        m.queue_depth = queue_depth_;
        m.queue_high_watermark = queue_hwm_;
    }
    {
        std::lock_guard<std::mutex> jlock(journal_mutex_);
        m.dead_letter_depth = dead_letters_.size();
        m.replay_journal_size = journal_.size();
    }
    {
        std::lock_guard<std::mutex> slock(sub_mutex_);
        m.active_subscriptions = subscribers_.size();
    }
    return m;
}

UniversalSensorBusPublisher::UniversalSensorBusPublisher(SensorEventBus& bus,
                                                         std::string instance_id)
    : bus_(bus), instance_id_(std::move(instance_id)) {}

void UniversalSensorBusPublisher::on_sensor_registered(const UniversalSensorDescriptor& d) {
    SensorEvent ev;
    ev.kind = SensorEventKind::SensorRegistered;
    ev.topic = make_sensor_topic(d.type, ev.kind);
    ev.priority = events::EventPriority::Normal;
    ev.sensor_id = d.id;
    ev.sensor_type = d.type;
    ev.building_mapping = d.building_mapping;
    ev.location = d.location;
    ev.health = d.health;
    ev.status = d.status;
    ev.event_time = d.updated_at;
    ev.source_instance = instance_id_;
    ev.requires_ack = d.capabilities.safety_critical;
    ev.summary = std::string("Registered ") + to_string(d.type) + " sensor " + d.metadata.name;
    (void)bus_.publish(std::move(ev));
}

void UniversalSensorBusPublisher::on_sensor_removed(domain::ids::SensorId id,
                                                    UniversalSensorType type,
                                                    const time::Timestamp& timestamp) {
    SensorEvent ev;
    ev.kind = SensorEventKind::SensorRemoved;
    ev.topic = make_sensor_topic(type, ev.kind);
    ev.priority = events::EventPriority::Normal;
    ev.sensor_id = id;
    ev.sensor_type = type;
    ev.event_time = timestamp;
    ev.source_instance = instance_id_;
    ev.summary = std::string("Removed ") + to_string(type) + " sensor id=" +
                 std::to_string(id.value());
    (void)bus_.publish(std::move(ev));
}

void UniversalSensorBusPublisher::on_sample_ingested(const UniversalSensorDescriptor& d,
                                                     const SensorSample& sample) {
    SensorEvent ev;
    ev.kind = SensorEventKind::SampleReceived;
    ev.priority = compute_sample_priority(d, sample);
    if (ev.priority == events::EventPriority::Critical ||
        sample.quality == SensorDataQuality::OutOfRange) {
        ev.kind = SensorEventKind::ThresholdAlert;
    }
    ev.topic = make_sensor_topic(d.type, ev.kind);
    ev.sequence = sample.sequence;
    ev.sensor_id = d.id;
    ev.sensor_type = d.type;
    ev.building_mapping = d.building_mapping;
    ev.location = d.location;
    ev.sample = sample;
    ev.health = d.health;
    ev.status = d.status;
    ev.event_time = sample.event_time;
    ev.source_instance = instance_id_;
    ev.requires_ack = d.capabilities.safety_critical;
    ev.correlation_id = d.id.value();
    ev.summary = std::string("Sample ") + to_string(d.type) + " seq=" +
                 std::to_string(sample.sequence);
    (void)bus_.publish(std::move(ev));
}

void UniversalSensorBusPublisher::on_lifecycle_changed(const UniversalSensorDescriptor& d,
                                                       SensorOperationalStatus previous_status) {
    SensorEvent ev;
    ev.kind = SensorEventKind::LifecycleChanged;
    ev.topic = make_sensor_topic(d.type, ev.kind);
    ev.priority = (d.status == SensorOperationalStatus::Faulted) ? events::EventPriority::Critical
                                                                 : events::EventPriority::Normal;
    ev.sensor_id = d.id;
    ev.sensor_type = d.type;
    ev.building_mapping = d.building_mapping;
    ev.location = d.location;
    ev.health = d.health;
    ev.status = d.status;
    ev.previous_status = previous_status;
    ev.event_time = d.updated_at;
    ev.source_instance = instance_id_;
    ev.requires_ack = d.capabilities.safety_critical;
    ev.summary = std::string("Lifecycle ") + to_string(previous_status) + " -> " +
                 to_string(d.status);
    (void)bus_.publish(std::move(ev));
}

void UniversalSensorBusPublisher::on_health_changed(const UniversalSensorDescriptor& d,
                                                    SensorHealth previous_health) {
    SensorEvent ev;
    ev.kind = SensorEventKind::HealthChanged;
    ev.topic = make_sensor_topic(d.type, ev.kind);
    if (d.health == SensorHealth::Faulted || d.health == SensorHealth::Offline ||
        d.health == SensorHealth::Tampered) {
        ev.priority = events::EventPriority::Critical;
    } else if (d.health == SensorHealth::Degraded || d.health == SensorHealth::Uncalibrated) {
        ev.priority = events::EventPriority::High;
    } else {
        ev.priority = events::EventPriority::Normal;
    }
    ev.sensor_id = d.id;
    ev.sensor_type = d.type;
    ev.building_mapping = d.building_mapping;
    ev.location = d.location;
    ev.health = d.health;
    ev.previous_health = previous_health;
    ev.status = d.status;
    ev.event_time = d.updated_at;
    ev.source_instance = instance_id_;
    ev.requires_ack = d.capabilities.safety_critical;
    ev.summary = std::string("Health ") + to_string(previous_health) + " -> " +
                 to_string(d.health);
    (void)bus_.publish(std::move(ev));
}

void UniversalSensorBusPublisher::on_calibration_updated(const UniversalSensorDescriptor& d) {
    SensorEvent ev;
    ev.kind = SensorEventKind::CalibrationChanged;
    ev.topic = make_sensor_topic(d.type, ev.kind);
    ev.priority = events::EventPriority::Normal;
    ev.sensor_id = d.id;
    ev.sensor_type = d.type;
    ev.building_mapping = d.building_mapping;
    ev.location = d.location;
    ev.health = d.health;
    ev.status = d.status;
    ev.event_time = d.updated_at;
    ev.source_instance = instance_id_;
    ev.summary = "Calibration updated: " + d.calibration.calibration_id;
    (void)bus_.publish(std::move(ev));
}

} // namespace firevision::sensors
