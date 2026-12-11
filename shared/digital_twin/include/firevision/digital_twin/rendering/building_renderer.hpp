#ifndef FIREVISION_DIGITAL_TWIN_RENDERING_BUILDING_RENDERER_HPP
#define FIREVISION_DIGITAL_TWIN_RENDERING_BUILDING_RENDERER_HPP

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/digital_twin/camera/camera_controller.hpp"
#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/digital_twin/rendering/render_snapshot.hpp"
#include "firevision/digital_twin/scene/layer_manager.hpp"
#include "firevision/digital_twin/scene/scene_graph.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/time/time.hpp"

namespace firevision::digital_twin {

struct BuildingFloorSpec {
    std::uint64_t floor_id{0U};
    std::uint32_t floor_index{0U};
    double elevation_m{0.0};
    double floor_height_m{3.2};
    std::string label{};
    std::vector<geometry::Point2D> footprint{};
};

struct BuildingRoomSpec {
    std::uint64_t room_id{0U};
    std::uint64_t floor_id{0U};
    std::string label{};
    double ceiling_height_m{3.0};
    std::vector<geometry::Point2D> boundary{};
    EpistemicVisualStatus epistemic{EpistemicVisualStatus::Known};
};

struct BuildingDoorSpec {
    std::uint64_t door_id{0U};
    std::uint64_t floor_id{0U};
    geometry::Point2D position{};
    double width_m{1.1};
    bool fire_rated{false};
    bool blocked{false};
    bool closed{false};
    std::string label{};
};

struct BuildingWindowSpec {
    std::uint64_t window_id{0U};
    std::uint64_t floor_id{0U};
    geometry::Point2D position{};
    double width_m{1.5};
    double sill_height_m{1.0};
    bool egress_capable{false};
};

struct BuildingStairSpec {
    std::uint64_t stair_id{0U};
    std::vector<std::uint64_t> floor_ids{};
    geometry::Point2D position{};
    double width_m{1.5};
    bool enclosed{true};
    bool blocked{false};
    std::string label{};
};

struct BuildingElevatorSpec {
    std::uint64_t elevator_id{0U};
    std::vector<std::uint64_t> floor_ids{};
    geometry::Point2D position{};
    double width_m{2.0};
    double depth_m{2.0};
    bool fire_service_capable{false};
    bool faulted{false};
    std::string label{};
};

struct BuildingEscapeRouteSpec {
    std::uint64_t route_id{0U};
    std::uint64_t floor_id{0U};
    std::vector<geometry::Point3D> points{};
    std::string label{};
};

struct BuildingGeometryInput {
    std::uint64_t building_id{0U};
    std::string building_name{};
    std::uint64_t map_revision{0U};
    std::uint64_t bsm_version{0U};
    bool degraded{false};
    std::string degraded_reason{};
    std::vector<BuildingFloorSpec> floors{};
    std::vector<BuildingRoomSpec> rooms{};
    std::vector<BuildingDoorSpec> doors{};
    std::vector<BuildingWindowSpec> windows{};
    std::vector<BuildingStairSpec> staircases{};
    std::vector<BuildingElevatorSpec> elevators{};
    std::vector<BuildingEscapeRouteSpec> escape_routes{};
};

// Single-owner, QNX-native 3D/2D Building Renderer synchronized with Building State.
class BuildingRenderer final {
public:
    explicit BuildingRenderer(const time::TimeProvider* time_provider = nullptr);
    ~BuildingRenderer() = default;

    BuildingRenderer(const BuildingRenderer&) = delete;
    BuildingRenderer& operator=(const BuildingRenderer&) = delete;
    BuildingRenderer(BuildingRenderer&&) = delete;
    BuildingRenderer& operator=(BuildingRenderer&&) = delete;

    void load_building(const BuildingGeometryInput& input);
    void update_sync_metadata(std::uint64_t bsm_version,
                              bool degraded,
                              std::string degraded_reason);
    bool update_door_visual(std::uint64_t door_id, bool blocked, bool closed);
    bool update_room_epistemic(std::uint64_t room_id, EpistemicVisualStatus epistemic);

    [[nodiscard]] SceneGraph& scene_graph() noexcept { return scene_; }
    [[nodiscard]] LayerManager& layer_manager() noexcept { return layers_; }
    [[nodiscard]] CameraController& camera() noexcept { return camera_; }
    [[nodiscard]] const CameraController& camera() const noexcept { return camera_; }

    // Two-phase ray-AABB + ray-triangle picking respecting visibility, explosion & section clip.
    [[nodiscard]] RayHit pick_ray(const Ray3D& ray) const;
    [[nodiscard]] RayHit pick_screen_point(double ndc_x, double ndc_y);

    // Produces an immutable RenderSnapshot atomically cached for lock-free consumers.
    [[nodiscard]] std::shared_ptr<const RenderSnapshot> render_frame(
        double dt_seconds = 0.0166667);
    [[nodiscard]] std::shared_ptr<const RenderSnapshot> latest_snapshot() const;

    [[nodiscard]] std::uint64_t bsm_version() const noexcept;
    [[nodiscard]] std::uint64_t map_revision() const noexcept;

private:
    static std::uint64_t make_node_id(EntityKind kind, std::uint64_t domain_id) noexcept;
    [[nodiscard]] time::Timestamp current_timestamp() const noexcept;

    const time::TimeProvider* time_provider_{nullptr};
    time::SteadyClock fallback_clock_{};

    mutable std::mutex mutex_{};
    SceneGraph scene_{};
    LayerManager layers_{};
    CameraController camera_{};

    std::uint64_t building_id_{0U};
    std::uint64_t map_revision_{0U};
    std::uint64_t bsm_version_{0U};
    bool degraded_{false};
    std::string degraded_reason_{};
    std::uint64_t frame_seq_{1U};

    mutable std::mutex snapshot_mutex_{};
    std::shared_ptr<const RenderSnapshot> latest_snapshot_{};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_RENDERING_BUILDING_RENDERER_HPP
