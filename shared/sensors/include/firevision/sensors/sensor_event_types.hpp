#ifndef FIREVISION_SENSORS_SENSOR_EVENT_TYPES_HPP
#define FIREVISION_SENSORS_SENSOR_EVENT_TYPES_HPP

#include <chrono>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <utility>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/sensors/sensor_types.hpp"

namespace firevision::sensors {

inline constexpr std::uint32_t kSensorEventMagic = 0x46565345U; // "FVSE"

enum class SensorEventKind : std::uint8_t {
    SampleReceived = 0U,
    ThresholdAlert = 1U,
    HealthChanged = 2U,
    LifecycleChanged = 3U,
    CalibrationChanged = 4U,
    SensorRegistered = 5U,
    SensorRemoved = 6U,
    WatchdogExpired = 7U
};

[[nodiscard]] constexpr const char* to_string(SensorEventKind kind) noexcept {
    switch (kind) {
        case SensorEventKind::SampleReceived: return "SampleReceived";
        case SensorEventKind::ThresholdAlert: return "ThresholdAlert";
        case SensorEventKind::HealthChanged: return "HealthChanged";
        case SensorEventKind::LifecycleChanged: return "LifecycleChanged";
        case SensorEventKind::CalibrationChanged: return "CalibrationChanged";
        case SensorEventKind::SensorRegistered: return "SensorRegistered";
        case SensorEventKind::SensorRemoved: return "SensorRemoved";
        case SensorEventKind::WatchdogExpired: return "WatchdogExpired";
    }
    return "SampleReceived";
}

[[nodiscard]] std::string make_sensor_topic(UniversalSensorType type, SensorEventKind kind);
[[nodiscard]] bool match_sensor_topic(const std::string& pattern, const std::string& topic) noexcept;

struct SensorEvent {
    std::uint64_t event_id{0U};
    std::uint64_t sequence{0U};
    SensorEventKind kind{SensorEventKind::SampleReceived};
    std::string topic{};
    events::EventPriority priority{events::EventPriority::Normal};
    domain::ids::SensorId sensor_id{};
    UniversalSensorType sensor_type{UniversalSensorType::Unspecified};
    SensorBuildingMapping building_mapping{};
    SensorLocation location{};
    std::optional<SensorSample> sample{};
    SensorHealth health{SensorHealth::Unknown};
    SensorHealth previous_health{SensorHealth::Unknown};
    SensorOperationalStatus status{SensorOperationalStatus::Provisioned};
    SensorOperationalStatus previous_status{SensorOperationalStatus::Provisioned};
    time::Timestamp event_time{};
    time::Timestamp publish_time{};
    std::string source_instance{};
    bool requires_ack{false};
    std::uint32_t retry_count{0U};
    std::uint64_t correlation_id{0U};
    std::string summary{};

    [[nodiscard]] bool operator==(const SensorEvent& other) const noexcept;
};

struct SensorEventFilter {
    std::string topic_pattern{"*"};
    events::EventPriority min_priority{events::EventPriority::Low};
    std::optional<SensorEventKind> kind{};
    std::optional<UniversalSensorType> sensor_type{};
    std::optional<domain::ids::BuildingId> building_id{};
    std::optional<domain::ids::FloorId> floor_id{};
    std::optional<domain::ids::ZoneId> zone_id{};
    std::optional<domain::ids::RoomId> room_id{};
    std::optional<domain::ids::SensorId> sensor_id{};
    std::function<bool(const SensorEvent&)> predicate{};

    [[nodiscard]] bool matches(const SensorEvent& ev) const;
};

struct DeliveryAck {
    std::uint64_t event_id{0U};
    std::string subscriber_name{};
    bool accepted{true};
    std::string reason{};
};

struct SensorRouteRule {
    std::string rule_id{};
    SensorEventFilter filter{};
    std::string ipc_endpoint{};
    bool forward_over_ipc{true};
    std::optional<events::EventPriority> priority_override{};
};

struct SensorReplayQuery {
    std::optional<time::Timestamp> from_time{};
    std::optional<time::Timestamp> to_time{};
    std::uint64_t from_sequence{0U};
    std::uint64_t to_sequence{0U};
    SensorEventFilter filter{};
    std::size_t max_events{0U};
};

class ISensorBusSubscriber {
public:
    virtual ~ISensorBusSubscriber() = default;
    [[nodiscard]] virtual std::string subscriber_name() const = 0;
    [[nodiscard]] virtual DeliveryAck on_sensor_event(const SensorEvent& event) = 0;
};

class IDigitalTwinSink {
public:
    virtual ~IDigitalTwinSink() = default;
    [[nodiscard]] virtual std::string sink_name() const = 0;
    [[nodiscard]] virtual core::Status on_twin_sensor_event(const SensorEvent& event) = 0;
};

class ISensorIpcTransport {
public:
    virtual ~ISensorIpcTransport() = default;
    [[nodiscard]] virtual core::Status send_frame(
        const std::string& endpoint,
        const std::vector<std::uint8_t>& frame_bytes) = 0;
    [[nodiscard]] virtual bool try_receive_frame(
        std::string& out_endpoint,
        std::vector<std::uint8_t>& out_frame_bytes) = 0;
};

class InMemorySensorIpcTransport final : public ISensorIpcTransport {
public:
    explicit InMemorySensorIpcTransport(std::size_t max_frames = 8192U)
        : max_frames_(max_frames == 0U ? 8192U : max_frames) {}

    [[nodiscard]] core::Status send_frame(
        const std::string& endpoint,
        const std::vector<std::uint8_t>& frame_bytes) override;

    [[nodiscard]] bool try_receive_frame(
        std::string& out_endpoint,
        std::vector<std::uint8_t>& out_frame_bytes) override;

    [[nodiscard]] std::size_t pending_frames() const noexcept;

private:
    std::size_t max_frames_;
    mutable std::mutex mutex_{};
    std::queue<std::pair<std::string, std::vector<std::uint8_t>>> queue_{};
};

class SensorEventCodec final {
public:
    [[nodiscard]] static std::vector<std::uint8_t> serialize(const SensorEvent& ev);
    [[nodiscard]] static core::Result<SensorEvent> deserialize(
        const std::vector<std::uint8_t>& bytes);
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_EVENT_TYPES_HPP
