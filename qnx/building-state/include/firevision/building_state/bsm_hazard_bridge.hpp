#ifndef FIREVISION_BUILDING_STATE_BSM_HAZARD_BRIDGE_HPP
#define FIREVISION_BUILDING_STATE_BSM_HAZARD_BRIDGE_HPP

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/status.hpp"
#include "firevision/sensors/fire_prediction_types.hpp"
#include "firevision/sensors/hazard_engine.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/sensors/sensor_event_types.hpp"
#include "firevision/sensors/sensor_fusion_types.hpp"

namespace firevision::building_state {

class BsmHazardBridge final : public sensors::ISensorBusSubscriber,
                              public sensors::IFusionOutputSink,
                              public sensors::IFirePredictionSink,
                              public sensors::IOccupancyIntelligenceSink {
public:
    BsmHazardBridge(const WorldStateManager& world_manager,
                    sensors::HazardEngine& hazard_engine,
                    std::string bridge_id = "bsm-hazard-bridge");

    BsmHazardBridge(const BsmHazardBridge&) = delete;
    BsmHazardBridge& operator=(const BsmHazardBridge&) = delete;

    // ISensorBusSubscriber (collects Gas, Water, Power, UPS, Pressure, Sprinkler telemetry)
    [[nodiscard]] std::string subscriber_name() const override { return bridge_id_; }
    [[nodiscard]] sensors::DeliveryAck on_sensor_event(
        const sensors::SensorEvent& event) override;

    // Downstream intelligence sinks updating unified room hazard inputs
    [[nodiscard]] std::string sink_name() const override { return bridge_id_; }
    [[nodiscard]] core::Status on_fusion_updated(
        const sensors::FusionZoneSummary& summary) override;
    [[nodiscard]] core::Status on_fire_prediction_updated(
        const sensors::FirePredictionResult& result) override;
    [[nodiscard]] core::Status on_occupancy_updated(
        const sensors::OccupancyIntelligenceSnapshot& snapshot) override;

    [[nodiscard]] std::vector<sensors::RoomHazardInput> build_room_inputs() const;
    [[nodiscard]] core::Result<sensors::BuildingHazardSnapshot> evaluate_now();

    [[nodiscard]] std::uint64_t evaluations_triggered() const noexcept;

private:
    struct RoomUtilityTelemetry {
        double gas_ppm{0.0};
        double water_flow_l_per_min{0.0};
        double water_depth_m{0.0};
        double pressure_delta_pa{0.0};
        double electrical_power_w{0.0};
        bool power_faulted{false};
        double ups_percent{100.0};
        bool sprinkler_active{false};
    };

    const WorldStateManager& world_manager_;
    sensors::HazardEngine& hazard_engine_;
    std::string bridge_id_;

    mutable std::mutex mutex_{};
    std::map<domain::ids::RoomId, RoomUtilityTelemetry> room_utilities_{};
    std::map<domain::ids::ZoneId, sensors::FusionZoneSummary> zone_fusion_{};
    std::map<domain::ids::RoomId, sensors::FusionZoneSummary> room_fusion_{};
    std::optional<sensors::FirePredictionResult> latest_prediction_{};
    std::optional<sensors::OccupancyIntelligenceSnapshot> latest_occupancy_{};
    std::atomic<std::uint64_t> evaluations_triggered_{0U};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BSM_HAZARD_BRIDGE_HPP
