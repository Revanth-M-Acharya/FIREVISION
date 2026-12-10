#include "firevision/sensors/sensor_event_publisher.hpp"

#include <utility>

namespace firevision::sensors {

EventBusSensorPublisher::EventBusSensorPublisher(events::EventBus& bus, std::string instance_id)
    : bus_(bus), instance_id_(std::move(instance_id)) {}

void EventBusSensorPublisher::dispatch_event(
    events::SupportedEventKind kind,
    std::string topic_name,
    events::EventPriority priority,
    domain::ids::SensorId id,
    const time::Timestamp& timestamp,
    std::string summary,
    std::vector<std::pair<std::string, std::string>> attrs) {
    events::BusEvent ev = events::make_bus_event(
        kind,
        events::EventSource{"UniversalSensorFramework", instance_id_, id.value()},
        timestamp,
        priority,
        std::move(summary),
        id.value());
    ev.metadata.topic = events::Topic{std::move(topic_name)};
    ev.metadata.attributes = std::move(attrs);
    const events::PublishResult res = bus_.publish_event(std::move(ev));
    if (res.accepted) {
        published_count_.fetch_add(1U, std::memory_order_relaxed);
    } else {
        rejected_count_.fetch_add(1U, std::memory_order_relaxed);
    }
}

void EventBusSensorPublisher::on_sensor_registered(const UniversalSensorDescriptor& d) {
    dispatch_event(
        events::SupportedEventKind::SensorUpdated,
        "sensors.registry.registered",
        events::EventPriority::Normal,
        d.id,
        d.updated_at,
        std::string("Registered ") + to_string(d.type) + " sensor " + d.metadata.name,
        {{"action", "registered"},
         {"sensor_type", to_string(d.type)},
         {"building_id", std::to_string(d.building_mapping.building_id.value())},
         {"floor_id", std::to_string(d.building_mapping.floor_id.value())}});
}

void EventBusSensorPublisher::on_sensor_removed(domain::ids::SensorId id,
                                                  UniversalSensorType type,
                                                  const time::Timestamp& timestamp) {
    dispatch_event(
        events::SupportedEventKind::SensorUpdated,
        "sensors.registry.removed",
        events::EventPriority::Normal,
        id,
        timestamp,
        std::string("Removed ") + to_string(type) + " sensor id=" + std::to_string(id.value()),
        {{"action", "removed"}, {"sensor_type", to_string(type)}});
}

void EventBusSensorPublisher::on_sample_ingested(const UniversalSensorDescriptor& d,
                                                   const SensorSample& sample) {
    events::EventPriority prio = events::EventPriority::Normal;
    if (sample.quality == SensorDataQuality::OutOfRange ||
        sample.quality == SensorDataQuality::CalibrationExpired) {
        prio = events::EventPriority::High;
    } else if (d.capabilities.safety_critical &&
               sample.payload_kind == SensorPayloadKind::BinaryState && sample.binary_state &&
               (d.type == UniversalSensorType::FireAlarm ||
                d.type == UniversalSensorType::Flame ||
                d.type == UniversalSensorType::ManualSwitch ||
                d.type == UniversalSensorType::Sprinkler)) {
        prio = events::EventPriority::Critical;
    } else if (d.capabilities.safety_critical) {
        prio = events::EventPriority::High;
    }

    dispatch_event(
        events::SupportedEventKind::SensorUpdated,
        std::string("sensors.reading.") + to_string(d.type),
        prio,
        d.id,
        sample.event_time,
        std::string("Sample from ") + to_string(d.type) + " seq=" +
            std::to_string(sample.sequence),
        {{"sensor_type", to_string(d.type)},
         {"quality", to_string(sample.quality)},
         {"confidence", std::to_string(sample.confidence)},
         {"calibrated_value", std::to_string(sample.calibrated_value)},
         {"binary_state", sample.binary_state ? "true" : "false"},
         {"sequence", std::to_string(sample.sequence)}});
}

void EventBusSensorPublisher::on_lifecycle_changed(const UniversalSensorDescriptor& d,
                                                     SensorOperationalStatus previous_status) {
    const events::EventPriority prio =
        (d.status == SensorOperationalStatus::Faulted) ? events::EventPriority::Critical
                                                       : events::EventPriority::Normal;
    dispatch_event(
        events::SupportedEventKind::SensorUpdated,
        std::string("sensors.lifecycle.") + to_string(d.type),
        prio,
        d.id,
        d.updated_at,
        std::string("Lifecycle ") + to_string(previous_status) + " -> " + to_string(d.status),
        {{"sensor_type", to_string(d.type)},
         {"previous_status", to_string(previous_status)},
         {"status", to_string(d.status)}});
}

void EventBusSensorPublisher::on_health_changed(const UniversalSensorDescriptor& d,
                                                  SensorHealth previous_health) {
    events::EventPriority prio = events::EventPriority::Normal;
    if (d.health == SensorHealth::Faulted || d.health == SensorHealth::Offline ||
        d.health == SensorHealth::Tampered) {
        prio = events::EventPriority::Critical;
    } else if (d.health == SensorHealth::Degraded || d.health == SensorHealth::Uncalibrated) {
        prio = events::EventPriority::High;
    }

    dispatch_event(
        events::SupportedEventKind::HealthChanged,
        std::string("sensors.health.") + to_string(d.type),
        prio,
        d.id,
        d.updated_at,
        std::string("Health ") + to_string(previous_health) + " -> " + to_string(d.health),
        {{"sensor_type", to_string(d.type)},
         {"previous_health", to_string(previous_health)},
         {"health", to_string(d.health)}});
}

void EventBusSensorPublisher::on_calibration_updated(const UniversalSensorDescriptor& d) {
    dispatch_event(
        events::SupportedEventKind::ConfigurationChanged,
        std::string("sensors.calibration.") + to_string(d.type),
        events::EventPriority::Normal,
        d.id,
        d.updated_at,
        "Calibration updated: " + d.calibration.calibration_id,
        {{"sensor_type", to_string(d.type)},
         {"calibration_id", d.calibration.calibration_id}});
}

std::uint64_t EventBusSensorPublisher::published_count() const noexcept {
    return published_count_.load(std::memory_order_relaxed);
}

std::uint64_t EventBusSensorPublisher::rejected_count() const noexcept {
    return rejected_count_.load(std::memory_order_relaxed);
}

} // namespace firevision::sensors
