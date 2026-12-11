#ifndef FIREVISION_DIGITAL_TWIN_RENDERING_MESH_BUILDER_HPP
#define FIREVISION_DIGITAL_TWIN_RENDERING_MESH_BUILDER_HPP

#include <cstdint>
#include <vector>

#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/spatial/spatial_acceleration.hpp"

namespace firevision::digital_twin {

// Pure, stateless, deterministic triangle-mesh & wireframe builders.
class MeshBuilder final {
public:
    [[nodiscard]] static TwinMeshData build_box(geometry::Point3D min_pt,
                                                geometry::Point3D max_pt,
                                                ColorRgba color,
                                                std::uint64_t node_id);

    [[nodiscard]] static TwinMeshData build_floor_slab(
        const std::vector<geometry::Point2D>& footprint,
        double z_base_m,
        double thickness_m,
        ColorRgba color,
        std::uint64_t node_id);

    [[nodiscard]] static TwinMeshData build_room_floor(
        const std::vector<geometry::Point2D>& boundary,
        double z_base_m,
        ColorRgba color,
        std::uint64_t node_id);

    [[nodiscard]] static std::vector<TwinMeshData> build_perimeter_walls(
        const std::vector<geometry::Point2D>& boundary,
        double z_base_m,
        double wall_height_m,
        double wall_thickness_m,
        ColorRgba color,
        std::uint64_t node_id);

    [[nodiscard]] static TwinMeshData build_door_portal(geometry::Point2D center,
                                                        double z_base_m,
                                                        double width_m,
                                                        double height_m,
                                                        ColorRgba color,
                                                        std::uint64_t node_id);

    [[nodiscard]] static TwinMeshData build_window_opening(geometry::Point2D center,
                                                           double z_base_m,
                                                           double sill_height_m,
                                                           double width_m,
                                                           double height_m,
                                                           ColorRgba color,
                                                           std::uint64_t node_id);

    [[nodiscard]] static TwinMeshData build_staircase(geometry::Point2D center,
                                                      double z_base_m,
                                                      double rise_height_m,
                                                      double width_m,
                                                      ColorRgba color,
                                                      std::uint64_t node_id);

    [[nodiscard]] static TwinMeshData build_elevator_shaft(geometry::Point2D center,
                                                           double z_base_m,
                                                           double shaft_height_m,
                                                           double width_m,
                                                           double depth_m,
                                                           ColorRgba color,
                                                           std::uint64_t node_id);

    [[nodiscard]] static std::vector<TwinLineSegment> build_escape_route_lines(
        const std::vector<geometry::Point3D>& points,
        ColorRgba color,
        std::uint64_t node_id);

    [[nodiscard]] static spatial::BoundingVolume compute_mesh_bounds(
        const TwinMeshData& mesh) noexcept;
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_RENDERING_MESH_BUILDER_HPP
