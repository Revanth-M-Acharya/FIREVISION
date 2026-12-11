#ifndef FIREVISION_DIGITAL_TWIN_RENDERING_FLOOR_RENDERER_HPP
#define FIREVISION_DIGITAL_TWIN_RENDERING_FLOOR_RENDERER_HPP

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/digital_twin/rendering/building_renderer.hpp"
#include "firevision/digital_twin/scene/layer_manager.hpp"
#include "firevision/geometry/geometry.hpp"

namespace firevision::digital_twin {

enum class FloorZoneOverlayKind : std::uint8_t {
    SafeZone = 0U,
    FireZone = 1U,
    SmokeZone = 2U,
    HazardZone = 3U,
    StructuralDamage = 4U
};

enum class DoorVisualState : std::uint8_t {
    Unknown = 0U,
    Open = 1U,
    Closed = 2U,
    Locked = 3U,
    Blocked = 4U,
    Breached = 5U
};

enum class WindowVisualState : std::uint8_t {
    Unknown = 0U,
    Intact = 1U,
    Open = 2U,
    BrokenVenting = 3U,
    Blocked = 4U
};

struct FloorNavEdgeSpec {
    std::uint64_t edge_id{0U};
    geometry::Point2D from{};
    geometry::Point2D to{};
    bool stair_connection{false};
    bool blocked{false};
    std::string label{};
};

struct FloorZoneOverlaySpec {
    std::uint64_t zone_or_room_id{0U};
    std::vector<geometry::Point2D> boundary{};
    FloorZoneOverlayKind kind{FloorZoneOverlayKind::SafeZone};
    double intensity{0.0}; // [0.0, 1.0]
    EpistemicVisualStatus epistemic{EpistemicVisualStatus::Known};
    std::string label{};

    FloorZoneOverlaySpec() = default;
    FloorZoneOverlaySpec(const FloorZoneOverlaySpec& other);
    FloorZoneOverlaySpec(FloorZoneOverlaySpec&& other) noexcept = default;
    FloorZoneOverlaySpec& operator=(const FloorZoneOverlaySpec& other);
    FloorZoneOverlaySpec& operator=(FloorZoneOverlaySpec&& other) noexcept = default;
    ~FloorZoneOverlaySpec() = default;
};

struct FloorPortalState {
    std::uint64_t id{0U};
    geometry::Point2D position{};
    double width_m{1.1};
    DoorVisualState door_state{DoorVisualState::Unknown};
    WindowVisualState window_state{WindowVisualState::Unknown};
    std::string label{};
};

struct FloorTacticalFrame {
    std::uint64_t floor_id{0U};
    double elevation_m{0.0};
    bool visible{true};
    float floor_alpha{1.0f};
    std::vector<TwinLineSegment> grid_lines{};
    std::vector<TwinLineSegment> nav_graph_lines{};
    std::vector<TwinLineSegment> stair_connector_lines{};
    std::vector<TwinMeshData> zone_overlay_meshes{};
    std::vector<TwinMeshData> door_meshes{};
    std::vector<TwinMeshData> window_meshes{};
    std::vector<TwinMeshData> damage_meshes{};
    std::vector<TwinLabelItem> labels{};

    FloorTacticalFrame() = default;
    FloorTacticalFrame(const FloorTacticalFrame& other);
    FloorTacticalFrame(FloorTacticalFrame&& other) noexcept = default;
    FloorTacticalFrame& operator=(const FloorTacticalFrame& other);
    FloorTacticalFrame& operator=(FloorTacticalFrame&& other) noexcept = default;
    ~FloorTacticalFrame() = default;
};

// Single-owner per-floor 2D/3D tactical renderer (Phase 4.2).
class FloorRenderer final {
public:
    FloorRenderer() = default;
    ~FloorRenderer() = default;

    FloorRenderer(const FloorRenderer&) = delete;
    FloorRenderer& operator=(const FloorRenderer&) = delete;

    void configure_floor(const BuildingFloorSpec& floor,
                         std::vector<BuildingRoomSpec> rooms);
    void set_floor_visible(std::uint64_t floor_id, bool visible);
    void set_floor_filter(std::optional<std::uint64_t> active_floor_id);
    void set_floor_alpha(std::uint64_t floor_id, float alpha);
    void set_grid_spacing(double spacing_m);

    void set_nav_edges(std::uint64_t floor_id, std::vector<FloorNavEdgeSpec> edges);
    void set_zone_overlays(std::uint64_t floor_id, std::vector<FloorZoneOverlaySpec> overlays);
    void set_door_state(std::uint64_t floor_id, const FloorPortalState& door);
    void set_window_state(std::uint64_t floor_id, const FloorPortalState& window);

    [[nodiscard]] std::optional<FloorTacticalFrame> build_floor_frame(
        std::uint64_t floor_id) const;
    [[nodiscard]] std::vector<FloorTacticalFrame> build_all_visible_frames() const;
    [[nodiscard]] std::optional<std::uint64_t> pick_room_at(
        std::uint64_t floor_id, double x_m, double y_m) const;

private:
    struct FloorEntry {
        BuildingFloorSpec spec{};
        std::vector<BuildingRoomSpec> rooms{};
        bool visible{true};
        float alpha{1.0f};
        std::vector<FloorNavEdgeSpec> nav_edges{};
        std::vector<FloorZoneOverlaySpec> overlays{};
        std::map<std::uint64_t, FloorPortalState> doors{};
        std::map<std::uint64_t, FloorPortalState> windows{};
    };

    [[nodiscard]] FloorTacticalFrame assemble_locked(const FloorEntry& f) const;

    mutable std::mutex mutex_{};
    std::map<std::uint64_t, FloorEntry> floors_{};
    std::optional<std::uint64_t> floor_filter_{};
    double grid_spacing_m_{2.0};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_RENDERING_FLOOR_RENDERER_HPP
