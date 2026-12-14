#ifndef FIREVISION_SENSORS_SENSOR_EVENT_BUS_HPP
#define FIREVISION_SENSORS_SENSOR_EVENT_BUS_HPP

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
#include <string>
#include <thread>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/sensors/sensor_event_publisher.hpp"
#include "firevision/sensors/sensor_event_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::sensors {

struct SensorEventBusConfig {
    std::size_t queue_capacity{8192U};
    events::BackpressurePolicy backpressure_policy{events::BackpressurePolicy::DropLowestPriority};
    std::chrono::milliseconds block_timeout{std::chrono::milliseconds(10)};
    bool timestamp_ordered{true};
    std::uint32_t max_retries{3U};
    std::size_t replay_journal_capacity{16384U};
    std::size_t dead_letter_capacity{1024U};
    std::size_t max_dispatch_batch{1024U};
};

struct SensorEventBusMetrics {
    std::uint64_t published{0U};
    std::uint64_t dispatched{0U};
    std::uint64_t delivered{0U};
    std::uint64_t acked{0U};
    std::uint64_t nacked{0U};
    std::uint64_t retried{0U};
    std::uint64_t dead_lettered{0U};
    std::uint64_t rejected_backpressure{0U};
    std::uint64_t dropped_backpressure{0U};
    std::uint64_t ipc_forwarded{0U};
    std::uint64_t ipc_ingested{0U};
    std::uint64_t ipc_errors{0U};
    std::uint64_t replayed{0U};
    std::uint64_t min_latency_ns{0U};
    std::uint64_t max_latency_ns{0U};
    std::uint64_t total_latency_ns{0U};
    std::size_t queue_depth{0U};
    std::size_t queue_high_watermark{0U};
    std::size_t dead_letter_depth{0U};
    std::size_t replay_journal_size{0U};
    std::size_t active_subscriptions{0U};

    [[nodiscard]] double average_latency_ns() const noexcept {
        if (dispatched == 0U) {
            return 0.0;
        }
        return static_cast<double>(total_latency_ns) / static_cast<double>(dispatched);
    }
};

struct SensorPublishStatus {
    bool accepted{false};
    bool dropped_existing{false};
    std::uint64_t event_id{0U};
    std::uint64_t sequence{0U};
    std::string reason{};
};

class SensorEventBus;

class ScopedSensorSubscription final {
public:
    ScopedSensorSubscription() noexcept = default;
    ScopedSensorSubscription(SensorEventBus* bus, std::uint64_t subscription_id) noexcept;
    ~ScopedSensorSubscription();

    ScopedSensorSubscription(const ScopedSensorSubscription&) = delete;
    ScopedSensorSubscription& operator=(const ScopedSensorSubscription&) = delete;
    ScopedSensorSubscription(ScopedSensorSubscription&& other) noexcept;
    ScopedSensorSubscription& operator=(ScopedSensorSubscription&& other) noexcept;

    [[nodiscard]] std::uint64_t id() const noexcept { return id_; }
    [[nodiscard]] bool is_active() const noexcept;
    void unsubscribe() noexcept;

private:
    SensorEventBus* bus_{nullptr};
    std::uint64_t id_{0U};
};

// Thread-safe real-time Sensor Event Bus:
// Sensor -> Event -> IPC -> Subscribers -> Digital Twin.
class SensorEventBus final {
public:
    explicit SensorEventBus(SensorEventBusConfig config = SensorEventBusConfig{},
                            const time::TimeProvider* time_provider = nullptr);
    ~SensorEventBus();

    SensorEventBus(const SensorEventBus&) = delete;
    SensorEventBus& operator=(const SensorEventBus&) = delete;
    SensorEventBus(SensorEventBus&&) = delete;
    SensorEventBus& operator=(SensorEventBus&&) = delete;

    [[nodiscard]] SensorPublishStatus publish(SensorEvent event);

    [[nodiscard]] std::uint64_t subscribe(SensorEventFilter filter,
                                          ISensorBusSubscriber* subscriber);
    [[nodiscard]] ScopedSensorSubscription subscribe_scoped(SensorEventFilter filter,
                                                            ISensorBusSubscriber* subscriber);
    [[nodiscard]] ScopedSensorSubscription subscribe_fn(
        std::string name,
        SensorEventFilter filter,
        std::function<DeliveryAck(const SensorEvent&)> callback);
    [[nodiscard]] ScopedSensorSubscription attach_digital_twin(
        IDigitalTwinSink* twin_sink,
        SensorEventFilter filter = SensorEventFilter{});
    void unsubscribe(std::uint64_t subscription_id) noexcept;

    core::Status add_route(SensorRouteRule rule);
    void clear_routes();
    void set_ipc_transport(ISensorIpcTransport* transport);
    [[nodiscard]] std::size_t pump_ipc(std::size_t max_frames = 256U);

    [[nodiscard]] std::size_t dispatch_pending();
    [[nodiscard]] std::size_t dispatch_up_to(std::size_t max_events);

    void start_async();
    void stop_async() noexcept;
    [[nodiscard]] bool is_async_running() const noexcept;

    [[nodiscard]] std::size_t replay(const SensorReplayQuery& query,
                                       ISensorBusSubscriber* target) const;
    [[nodiscard]] std::size_t replay_to_bus(const SensorReplayQuery& query);
    [[nodiscard]] std::vector<SensorEvent> replay_journal_snapshot() const;
    [[nodiscard]] std::vector<SensorEvent> dead_letter_events() const;
    void clear_dead_letters();

    [[nodiscard]] SensorEventBusMetrics metrics() const noexcept;

private:
    // TODO(QNX-RTOS): Temporary workaround for GCC 12.2 -Wmaybe-uninitialized false positive
    // when moving std::optional<SensorSample> inside SensorEvent by value. This std::unique_ptr
    // queue storage is NOT the intended final RTOS architecture. Once QNX SDP 8.0 verification
    // is complete, refactor SensorEventBus to use a deterministic fixed-capacity preallocated
    // object pool or ring buffer while preserving the current public API.
    struct QueuedEntry {
        std::unique_ptr<SensorEvent> event{};
        std::uint64_t arrival_order{0U};
    };

    struct SubscriptionEntry {
        std::uint64_t id{0U};
        SensorEventFilter filter{};
        ISensorBusSubscriber* external_sub{nullptr};
        std::shared_ptr<ISensorBusSubscriber> owned_sub{};
        bool active{true};
    };

    [[nodiscard]] time::Timestamp current_timestamp() const noexcept;
    [[nodiscard]] bool evict_locked(events::EventPriority incoming_priority) noexcept;
    [[nodiscard]] std::unique_ptr<SensorEvent> pop_next_locked() noexcept;
    void insert_queue_locked(SensorEvent event);
    void record_journal_locked(const SensorEvent& event);
    void push_dead_letter_locked(SensorEvent event);
    void forward_routes(const SensorEvent& event);
    void deliver_event(SensorEvent event);

    SensorEventBusConfig config_;
    time::DefaultTimeProvider default_time_{};
    const time::TimeProvider* time_provider_;

    mutable std::mutex queue_mutex_{};
    std::condition_variable queue_cv_{};
    std::array<std::vector<QueuedEntry>, 4U> buckets_{};
    std::size_t queue_depth_{0U};
    std::size_t queue_hwm_{0U};
    std::uint64_t next_arrival_{1U};
    bool queue_shutdown_{false};

    mutable std::mutex sub_mutex_{};
    std::vector<SubscriptionEntry> subscribers_{};

    mutable std::mutex route_mutex_{};
    std::vector<SensorRouteRule> routes_{};
    ISensorIpcTransport* ipc_transport_{nullptr};

    mutable std::mutex journal_mutex_{};
    std::deque<SensorEvent> journal_{};
    std::deque<SensorEvent> dead_letters_{};

    std::atomic<std::uint64_t> next_event_id_{1U};
    std::atomic<std::uint64_t> next_sub_id_{1U};

    std::atomic<std::uint64_t> published_{0U};
    std::atomic<std::uint64_t> dispatched_{0U};
    std::atomic<std::uint64_t> delivered_{0U};
    std::atomic<std::uint64_t> acked_{0U};
    std::atomic<std::uint64_t> nacked_{0U};
    std::atomic<std::uint64_t> retried_{0U};
    std::atomic<std::uint64_t> dead_lettered_{0U};
    std::atomic<std::uint64_t> rejected_bp_{0U};
    std::atomic<std::uint64_t> dropped_bp_{0U};
    std::atomic<std::uint64_t> ipc_forwarded_{0U};
    std::atomic<std::uint64_t> ipc_ingested_{0U};
    std::atomic<std::uint64_t> ipc_errors_{0U};
    std::atomic<std::uint64_t> replayed_{0U};

    mutable std::mutex latency_mutex_{};
    std::uint64_t min_latency_ns_{0U};
    std::uint64_t max_latency_ns_{0U};
    std::uint64_t total_latency_ns_{0U};

    std::atomic<bool> async_running_{false};
    std::thread async_thread_{};
};

// Adapts UniversalSensorManager notifications into structured SensorEventBus publications.
class UniversalSensorBusPublisher final : public ISensorEventPublisher {
public:
    explicit UniversalSensorBusPublisher(SensorEventBus& bus,
                                         std::string instance_id = "sensor-bus-pub");

    UniversalSensorBusPublisher(const UniversalSensorBusPublisher&) = delete;
    UniversalSensorBusPublisher& operator=(const UniversalSensorBusPublisher&) = delete;

    void on_sensor_registered(const UniversalSensorDescriptor& descriptor) override;
    void on_sensor_removed(domain::ids::SensorId id,
                           UniversalSensorType type,
                           const time::Timestamp& timestamp) override;
    void on_sample_ingested(const UniversalSensorDescriptor& descriptor,
                            const SensorSample& sample) override;
    void on_lifecycle_changed(const UniversalSensorDescriptor& descriptor,
                              SensorOperationalStatus previous_status) override;
    void on_health_changed(const UniversalSensorDescriptor& descriptor,
                           SensorHealth previous_health) override;
    void on_calibration_updated(const UniversalSensorDescriptor& descriptor) override;

private:
    SensorEventBus& bus_;
    std::string instance_id_;
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_EVENT_BUS_HPP
