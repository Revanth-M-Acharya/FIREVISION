#ifndef FIREVISION_BUILDING_STATE_BSM_SENSOR_SINK_HPP
#define FIREVISION_BUILDING_STATE_BSM_SENSOR_SINK_HPP

#include <atomic>
#include <cstdint>
#include <mutex>
#include <set>
#include <string>

#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/status.hpp"
#include "firevision/sensors/sensor_event_types.hpp"

namespace firevision::building_state {

class BsmDigitalTwinSensorSink final : public sensors::IDigitalTwinSink {
public:
    explicit BsmDigitalTwinSensorSink(WorldStateManager& world_manager,
                                      std::string sink_id = "bsm-digital-twin-sink");

    BsmDigitalTwinSensorSink(const BsmDigitalTwinSensorSink&) = delete;
    BsmDigitalTwinSensorSink& operator=(const BsmDigitalTwinSensorSink&) = delete;

    [[nodiscard]] std::string sink_name() const override { return sink_id_; }
    [[nodiscard]] core::Status on_twin_sensor_event(const sensors::SensorEvent& ev) override;

    [[nodiscard]] std::uint64_t applied_count() const noexcept;
    [[nodiscard]] std::uint64_t failed_count() const noexcept;

private:
    core::Status ensure_registered_locked(const sensors::SensorEvent& ev);

    WorldStateManager& world_manager_;
    std::string sink_id_;
    mutable std::mutex mutex_{};
    std::set<domain::ids::SensorId> known_sensors_{};
    std::uint64_t next_env_seq_{1U};
    std::atomic<std::uint64_t> applied_count_{0U};
    std::atomic<std::uint64_t> failed_count_{0U};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BSM_SENSOR_SINK_HPP
