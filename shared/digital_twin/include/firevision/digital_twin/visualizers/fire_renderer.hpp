#ifndef FIREVISION_DIGITAL_TWIN_VISUALIZERS_FIRE_RENDERER_HPP
#define FIREVISION_DIGITAL_TWIN_VISUALIZERS_FIRE_RENDERER_HPP

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/sensors/fire_prediction_types.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::digital_twin {

struct RoomHeatGeometry {
    std::uint64_t room_id{0U};
    std::uint64_t floor_id{0U};
    std::uint64_t zone_id{0U};
    double elevation_m{0.0};
    std::vector<geometry::Point2D> boundary{};
};

struct FireBarrierVisual {
    std::uint64_t barrier_id{0U};
    std::uint64_t floor_id{0U};
    geometry::Point2D start{};
    geometry::Point2D end{};
    bool intact{true};
    double heat_load_kw_m2{0.0};
};

struct VentilationFlowVisual {
    std::uint64_t flow_id{0U};
    std::uint64_t floor_id{0U};
    geometry::Point3D origin{};
    geometry::Vector3D velocity_mps{};
};

struct FireHeatmapCell {
    std::uint64_t room_id{0U};
    std::uint64_t floor_id{0U};
    std::uint64_t zone_id{0U};
    double elevation_m{0.0};
    double temperature_k{293.15};
    double smoke_density{0.0};
    double heat_flux_kw_m2{0.0};
    double burn_intensity{0.0};
    double flashover_risk{0.0};
    double backdraft_risk{0.0};
    bool flashover_alert{false};
    bool backdraft_alert{false};
    ColorRgba heat_color{};
    ColorRgba smoke_color{};
};

struct FireSmokeRenderFrame {
    time::Timestamp generated_at{};
    sensors::PredictionHorizon active_horizon{sensors::PredictionHorizon::TenSeconds};
    double anim_phase{0.0};
    std::optional<std::uint64_t> active_floor_filter{};
    std::size_t affected_rooms{0U};
    std::size_t flashover_count{0U};
    std::size_t backdraft_count{0U};

    std::vector<FireHeatmapCell> cells{};
    std::vector<TwinMeshData> thermal_meshes{};
    std::vector<TwinMeshData> smoke_meshes{};
    std::vector<TwinMeshData> warning_beacons{};
    std::vector<TwinLineSegment> spread_contour_lines{};
    std::vector<TwinLineSegment> airflow_lines{};
    std::vector<TwinLineSegment> barrier_lines{};
    std::vector<TwinLabelItem> labels{};

    FireSmokeRenderFrame() = default;
    FireSmokeRenderFrame(const FireSmokeRenderFrame& other);
    FireSmokeRenderFrame(FireSmokeRenderFrame&& other) noexcept = default;
    FireSmokeRenderFrame& operator=(const FireSmokeRenderFrame& other);
    FireSmokeRenderFrame& operator=(FireSmokeRenderFrame&& other) noexcept = default;
    ~FireSmokeRenderFrame() = default;
};

// Fire, Smoke, Thermal Heatmap & 10s/30s/1m/5m Prediction Renderer (Phase 4.4).
class FireRenderer final : public sensors::IFirePredictionSink,
                           public sensors::IHazardEngineSink {
public:
    explicit FireRenderer(std::string renderer_id = "dt-fire-renderer");
    ~FireRenderer() override = default;

    FireRenderer(const FireRenderer&) = delete;
    FireRenderer& operator=(const FireRenderer&) = delete;

    void set_room_geometry(RoomHeatGeometry geom);
    void upsert_fire_barrier(FireBarrierVisual barrier);
    void upsert_ventilation_flow(VentilationFlowVisual flow);
    void set_horizon(sensors::PredictionHorizon horizon);
    void set_floor_filter(std::optional<std::uint64_t> floor_id);

    [[nodiscard]] std::string sink_name() const override { return id_; }
    [[nodiscard]] core::Status on_fire_prediction_updated(
        const sensors::FirePredictionResult& result) override;
    [[nodiscard]] core::Status on_hazard_updated(
        const sensors::BuildingHazardSnapshot& snapshot) override;

    [[nodiscard]] FireSmokeRenderFrame build_frame(
        const time::Timestamp& now,
        double anim_phase = 0.0) const;

private:
    std::string id_;
    mutable std::mutex mutex_{};
    std::map<std::uint64_t, RoomHeatGeometry> room_geom_{};
    std::map<std::uint64_t, FireBarrierVisual> barriers_{};
    std::map<std::uint64_t, VentilationFlowVisual> flows_{};
    std::optional<sensors::FirePredictionResult> latest_prediction_{};
    std::optional<sensors::BuildingHazardSnapshot> latest_hazard_{};
    sensors::PredictionHorizon active_horizon_{sensors::PredictionHorizon::TenSeconds};
    std::optional<std::uint64_t> floor_filter_{};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_VISUALIZERS_FIRE_RENDERER_HPP
