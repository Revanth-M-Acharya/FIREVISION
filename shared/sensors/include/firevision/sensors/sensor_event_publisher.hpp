#ifndef FIREVISION_SENSORS_SENSOR_EVENT_PUBLISHER_HPP
#define FIREVISION_SENSORS_SENSOR_EVENT_PUBLISHER_HPP

#include <atomic>
#include <cstdint>
#include <string>

#include "firevision/events/event_bus.hpp"
#include "firevision/sensors/sensor_types.hpp"

namespace firevision::sensors {

class ISensorEventPublisher {
public:
    virtual ~ISensorEventPublisher() = default;

    virtual void on_sensor_registered(const UniversalSensorDescriptor& descriptor) = 0;
    virtual void on_sensor_removed(domain::ids::SensorId id,
                                   UniversalSensorType type,
                                   const time::Timestamp& timestamp) = 0;
    virtual void on_sample_ingested(const UniversalSensorDescriptor& descriptor,
                                    const SensorSample& sample) = 0;
    virtual void on_lifecycle_changed(const UniversalSensorDescriptor& descriptor,
                                      SensorOperationalStatus previous_status) = 0;
    virtual void on_health_changed(const UniversalSensorDescriptor& descriptor,
                                   SensorHealth previous_health) = 0;
    virtual void on_calibration_updated(const UniversalSensorDescriptor& descriptor) = 0;
};

class NullSensorEventPublisher final : public ISensorEventPublisher {
public:
    void on_sensor_registered(const UniversalSensorDescriptor&) override {}
    void on_sensor_removed(domain::ids::SensorId,
                           UniversalSensorType,
                           const time::Timestamp&) override {}
    void on_sample_ingested(const UniversalSensorDescriptor&, const SensorSample&) override {}
    void on_lifecycle_changed(const UniversalSensorDescriptor&,
                              SensorOperationalStatus) override {}
    void on_health_changed(const UniversalSensorDescriptor&, SensorHealth) override {}
    void on_calibration_updated(const UniversalSensorDescriptor&) override {}
};

class EventBusSensorPublisher final : public ISensorEventPublisher {
public:
    explicit EventBusSensorPublisher(events::EventBus& bus,
                                     std::string instance_id = "sensor-framework");

    EventBusSensorPublisher(const EventBusSensorPublisher&) = delete;
    EventBusSensorPublisher& operator=(const EventBusSensorPublisher&) = delete;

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

    [[nodiscard]] std::uint64_t published_count() const noexcept;
    [[nodiscard]] std::uint64_t rejected_count() const noexcept;

private:
    void dispatch_event(events::SupportedEventKind kind,
                        std::string topic_name,
                        events::EventPriority priority,
                        domain::ids::SensorId id,
                        const time::Timestamp& timestamp,
                        std::string summary,
                        std::vector<std::pair<std::string, std::string>> attrs);

    events::EventBus& bus_;
    std::string instance_id_;
    std::atomic<std::uint64_t> published_count_{0U};
    std::atomic<std::uint64_t> rejected_count_{0U};
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_EVENT_PUBLISHER_HPP
