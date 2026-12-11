#ifndef FIREVISION_DIGITAL_TWIN_VISUALIZERS_OCCUPANCY_RENDERER_HPP
#define FIREVISION_DIGITAL_TWIN_VISUALIZERS_OCCUPANCY_RENDERER_HPP

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::digital_twin {

enum class OccupantGlyphShape : std::uint8_t {
    StandardCircle = 0U,
    FirefighterShield = 1U,
    VisitorCapsule = 2U,
    DisabledWheelchair = 3U,
    ChildSmallDiamond = 4U,
    PatientStretcher = 5U,
    SecurityBadge = 6U,
    MaintenanceWrench = 7U
};

[[nodiscard]] constexpr const char* to_string(OccupantGlyphShape shape) noexcept {
    switch (shape) {
        case OccupantGlyphShape::StandardCircle: return "StandardCircle";
        case OccupantGlyphShape::FirefighterShield: return "FirefighterShield";
        case OccupantGlyphShape::VisitorCapsule: return "VisitorCapsule";
        case OccupantGlyphShape::DisabledWheelchair: return "DisabledWheelchair";
        case OccupantGlyphShape::ChildSmallDiamond: return "ChildSmallDiamond";
        case OccupantGlyphShape::PatientStretcher: return "PatientStretcher";
        case OccupantGlyphShape::SecurityBadge: return "SecurityBadge";
        case OccupantGlyphShape::MaintenanceWrench: return "MaintenanceWrench";
    }
    return "StandardCircle";
}

struct OccupantZoneGeometry {
    std::uint64_t room_id{0U};
    std::uint64_t floor_id{0U};
    std::uint64_t zone_id{0U};
    double elevation_m{0.0};
    double area_m2{25.0};
    std::vector<geometry::Point2D> boundary{};
};

struct OccupantVisualState {
    std::uint64_t track_id{0U};
    sensors::TrackedPersonRole role{sensors::TrackedPersonRole::People};
    OccupantGlyphShape glyph_shape{OccupantGlyphShape::StandardCircle};
    std::uint32_t group_count{1U};
    std::string label{};
    std::uint64_t floor_id{0U};
    std::uint64_t zone_id{0U};
    std::uint64_t room_id{0U};
    geometry::Point3D position{};
    double speed_m_per_s{0.0};
    double heading_deg{0.0};
    double confidence{0.0};
    sensors::MovementState movement_state{sensors::MovementState::Unknown};
    bool stale{false};
    bool trapped_or_stalled{false};
    bool vulnerable{false};
    bool requires_assistance{false};
    bool simulated{false};
    bool evacuated{false};
    EpistemicVisualStatus epistemic{EpistemicVisualStatus::Unknown};
    std::string destination_label{};
    std::optional<double> estimated_eta_s{};
    double evacuation_priority_score{0.0};
    ColorRgba glyph_color{palette::kPrimary};
};

struct CongestionZoneVisual {
    std::uint64_t floor_id{0U};
    std::uint64_t zone_id{0U};
    std::uint64_t room_id{0U};
    std::uint32_t headcount{0U};
    std::uint32_t stalled_or_trapped{0U};
    std::uint32_t vulnerable_count{0U};
    double density_ratio{0.0};
    bool congested{false};
    ColorRgba heat_color{};
};

struct OccupancyRenderFrame {
    time::Timestamp generated_at{};
    std::uint64_t snapshot_sequence{0U};
    double anim_phase{0.0};
    std::optional<std::uint64_t> active_floor_filter{};
    std::optional<sensors::TrackedPersonRole> active_role_filter{};
    std::size_t total_rendered_tracks{0U};
    std::size_t trapped_or_stalled_count{0U};
    std::size_t vulnerable_count{0U};
    std::size_t group_total_people{0U};
    std::size_t congested_zone_count{0U};

    std::vector<OccupantVisualState> occupants{};
    std::vector<CongestionZoneVisual> congestion_zones{};
    std::vector<TwinMeshData> glyph_meshes{};
    std::vector<TwinMeshData> trapped_halo_meshes{};
    std::vector<TwinMeshData> congestion_meshes{};
    std::vector<TwinLineSegment> historical_trail_lines{};
    std::vector<TwinLineSegment> predicted_path_lines{};
    std::vector<TwinLineSegment> destination_lines{};
    std::vector<TwinLabelItem> labels{};

    OccupancyRenderFrame() = default;
    OccupancyRenderFrame(const OccupancyRenderFrame& other);
    OccupancyRenderFrame(OccupancyRenderFrame&& other) noexcept = default;
    OccupancyRenderFrame& operator=(const OccupancyRenderFrame& other);
    OccupancyRenderFrame& operator=(OccupancyRenderFrame&& other) noexcept = default;
    ~OccupancyRenderFrame() = default;
};

// Multi-role Occupant, Breadcrumb Trail, Trajectory (10s/30s/60s), Crowd Density & Trapped Alert Renderer (Phase 4.5).
class OccupancyRenderer final : public sensors::IOccupancyIntelligenceSink {
public:
    static constexpr std::size_t kMaxBreadcrumbPointsPerTrack = 128U;

    explicit OccupancyRenderer(std::string renderer_id = "dt-occupancy-renderer");
    ~OccupancyRenderer() override = default;

    OccupancyRenderer(const OccupancyRenderer&) = delete;
    OccupancyRenderer& operator=(const OccupancyRenderer&) = delete;

    void set_room_geometry(OccupantZoneGeometry geom);
    void set_floor_filter(std::optional<std::uint64_t> floor_id);
    void set_role_filter(std::optional<sensors::TrackedPersonRole> role);
    void set_congestion_threshold(std::uint32_t headcount_threshold) noexcept;

    [[nodiscard]] std::string sink_name() const override { return id_; }
    [[nodiscard]] core::Status on_occupancy_updated(
        const sensors::OccupancyIntelligenceSnapshot& snapshot) override;

    [[nodiscard]] OccupancyRenderFrame build_occupancy_visuals(
        const time::Timestamp& now,
        double anim_phase = 0.0) const;

    [[nodiscard]] std::size_t cached_trail_length(std::uint64_t track_id) const noexcept;
    [[nodiscard]] static OccupantGlyphShape shape_for(
        sensors::TrackedPersonRole role) noexcept;

private:
    std::string id_;
    mutable std::mutex mutex_{};
    std::map<std::uint64_t, OccupantZoneGeometry> room_geom_{};
    std::optional<sensors::OccupancyIntelligenceSnapshot> latest_snapshot_{};
    std::map<std::uint64_t, std::deque<geometry::Point3D>> breadcrumb_trails_{};
    std::optional<std::uint64_t> floor_filter_{};
    std::optional<sensors::TrackedPersonRole> role_filter_{};
    std::uint32_t congestion_threshold_{5U};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_VISUALIZERS_OCCUPANCY_RENDERER_HPP
