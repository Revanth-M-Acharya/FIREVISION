#ifndef FIREVISION_SENSORS_SENSOR_INTERFACE_HPP
#define FIREVISION_SENSORS_SENSOR_INTERFACE_HPP

#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/sensors/sensor_types.hpp"

namespace firevision::sensors {

class SensorLifecycle final {
public:
    [[nodiscard]] static bool can_transition(SensorOperationalStatus from,
                                             SensorOperationalStatus to) noexcept;
};

class ISensor {
public:
    virtual ~ISensor() = default;

    [[nodiscard]] virtual domain::ids::SensorId id() const noexcept = 0;
    [[nodiscard]] virtual UniversalSensorType type() const noexcept = 0;
    [[nodiscard]] virtual UniversalSensorDescriptor descriptor() const = 0;
    [[nodiscard]] virtual std::optional<SensorSample> latest_sample() const = 0;
    [[nodiscard]] virtual std::vector<SensorSample> recent_samples() const = 0;
    [[nodiscard]] virtual SensorOperationalStatus status() const noexcept = 0;
    [[nodiscard]] virtual SensorHealth health() const noexcept = 0;
    [[nodiscard]] virtual double confidence() const noexcept = 0;
    [[nodiscard]] virtual SensorDataQuality quality() const noexcept = 0;
    [[nodiscard]] virtual SensorRuntimeStatistics statistics() const noexcept = 0;

    [[nodiscard]] virtual core::Status transition_to(SensorOperationalStatus target,
                                                       const time::Timestamp& now) = 0;
    [[nodiscard]] virtual core::Status update_health(SensorHealth new_health,
                                                       const time::Timestamp& now) = 0;
    [[nodiscard]] virtual core::Status apply_calibration(const SensorCalibration& calibration,
                                                           const time::Timestamp& now) = 0;
    [[nodiscard]] virtual core::Result<SensorSample> ingest_sample(
        SensorSample sample,
        const time::Timestamp& now) = 0;
    [[nodiscard]] virtual SensorHealth evaluate_watchdog(const time::Timestamp& now) = 0;
    virtual void record_event_published() noexcept = 0;
};

// Thread-safe, single-owner RAII sensor device implementation.
class ManagedSensor final : public ISensor {
public:
    explicit ManagedSensor(UniversalSensorDescriptor initial_descriptor,
                           std::size_t max_history = kDefaultSampleHistoryCapacity);

    ManagedSensor(const ManagedSensor&) = delete;
    ManagedSensor& operator=(const ManagedSensor&) = delete;
    ManagedSensor(ManagedSensor&&) = delete;
    ManagedSensor& operator=(ManagedSensor&&) = delete;
    ~ManagedSensor() override = default;

    [[nodiscard]] domain::ids::SensorId id() const noexcept override;
    [[nodiscard]] UniversalSensorType type() const noexcept override;
    [[nodiscard]] UniversalSensorDescriptor descriptor() const override;
    [[nodiscard]] std::optional<SensorSample> latest_sample() const override;
    [[nodiscard]] std::vector<SensorSample> recent_samples() const override;
    [[nodiscard]] SensorOperationalStatus status() const noexcept override;
    [[nodiscard]] SensorHealth health() const noexcept override;
    [[nodiscard]] double confidence() const noexcept override;
    [[nodiscard]] SensorDataQuality quality() const noexcept override;
    [[nodiscard]] SensorRuntimeStatistics statistics() const noexcept override;

    [[nodiscard]] core::Status transition_to(SensorOperationalStatus target,
                                               const time::Timestamp& now) override;
    [[nodiscard]] core::Status update_health(SensorHealth new_health,
                                               const time::Timestamp& now) override;
    [[nodiscard]] core::Status apply_calibration(const SensorCalibration& calibration,
                                                   const time::Timestamp& now) override;
    [[nodiscard]] core::Result<SensorSample> ingest_sample(
        SensorSample sample,
        const time::Timestamp& now) override;
    [[nodiscard]] SensorHealth evaluate_watchdog(const time::Timestamp& now) override;
    void record_event_published() noexcept override;

private:
    mutable std::mutex mutex_;
    UniversalSensorDescriptor descriptor_;
    std::size_t max_history_;
    std::deque<SensorSample> history_{};
};

} // namespace firevision::sensors

#endif // FIREVISION_SENSORS_SENSOR_INTERFACE_HPP
