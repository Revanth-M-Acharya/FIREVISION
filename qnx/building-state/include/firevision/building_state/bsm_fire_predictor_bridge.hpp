#ifndef FIREVISION_BUILDING_STATE_BSM_FIRE_PREDICTOR_BRIDGE_HPP
#define FIREVISION_BUILDING_STATE_BSM_FIRE_PREDICTOR_BRIDGE_HPP

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/status.hpp"
#include "firevision/sensors/fire_prediction_engine.hpp"
#include "firevision/sensors/sensor_fusion_types.hpp"

namespace firevision::building_state {

class BsmFirePredictionBridge final : public sensors::IFusionOutputSink {
public:
    BsmFirePredictionBridge(const WorldStateManager& world_manager,
                            sensors::FireBehaviourPredictor& predictor,
                            std::string bridge_id = "bsm-fire-predictor-bridge",
                            bool auto_predict_on_fusion = false);

    BsmFirePredictionBridge(const BsmFirePredictionBridge&) = delete;
    BsmFirePredictionBridge& operator=(const BsmFirePredictionBridge&) = delete;

    void set_room_material(domain::ids::RoomId room_id, sensors::FireMaterialClass material);
    void set_room_sprinkler_active(domain::ids::RoomId room_id, bool active);
    void upsert_hvac_flow(sensors::HvacFlowInput hvac);

    [[nodiscard]] sensors::FirePredictionInput build_input() const;
    [[nodiscard]] core::Result<sensors::FirePredictionResult> predict_now();

    [[nodiscard]] std::string sink_name() const override { return bridge_id_; }
    [[nodiscard]] core::Status on_fusion_updated(
        const sensors::FusionZoneSummary& summary) override;

    [[nodiscard]] std::uint64_t predictions_triggered() const noexcept;

private:
    const WorldStateManager& world_manager_;
    sensors::FireBehaviourPredictor& predictor_;
    std::string bridge_id_;
    bool auto_predict_on_fusion_;

    mutable std::mutex mutex_{};
    std::map<domain::ids::RoomId, sensors::FireMaterialClass> material_overrides_{};
    std::map<domain::ids::RoomId, bool> sprinkler_overrides_{};
    std::map<std::uint64_t, sensors::HvacFlowInput> hvac_flows_{};
    std::map<domain::ids::ZoneId, sensors::FusionZoneSummary> zone_fusion_cache_{};
    std::map<domain::ids::RoomId, sensors::FusionZoneSummary> room_fusion_cache_{};
    std::atomic<std::uint64_t> predictions_triggered_{0U};
};

} // namespace firevision::building_state

#endif // FIREVISION_BUILDING_STATE_BSM_FIRE_PREDICTOR_BRIDGE_HPP
