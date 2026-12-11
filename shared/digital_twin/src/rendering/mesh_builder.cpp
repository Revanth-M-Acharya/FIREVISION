#include "firevision/digital_twin/rendering/mesh_builder.hpp"

#include <algorithm>
#include <cmath>

namespace firevision::digital_twin {

namespace {

void append_quad(TwinMeshData& m,
                 geometry::Point3D p0,
                 geometry::Point3D p1,
                 geometry::Point3D p2,
                 geometry::Point3D p3,
                 float nx,
                 float ny,
                 float nz,
                 ColorRgba c,
                 std::uint64_t node_id) {
    const std::uint32_t base = static_cast<std::uint32_t>(m.vertices.size());
    auto push_v = [&](geometry::Point3D p) {
        TwinVertex v;
        v.x = static_cast<float>(p.x);
        v.y = static_cast<float>(p.y);
        v.z = static_cast<float>(p.z);
        v.nx = nx;
        v.ny = ny;
        v.nz = nz;
        v.color = c;
        v.node_id = node_id;
        m.vertices.push_back(v);
    };
    push_v(p0);
    push_v(p1);
    push_v(p2);
    push_v(p3);
    m.indices.push_back(base + 0U);
    m.indices.push_back(base + 1U);
    m.indices.push_back(base + 2U);
    m.indices.push_back(base + 0U);
    m.indices.push_back(base + 2U);
    m.indices.push_back(base + 3U);
}

void merge_mesh(TwinMeshData& dst, const TwinMeshData& src) {
    const std::uint32_t base = static_cast<std::uint32_t>(dst.vertices.size());
    dst.vertices.insert(dst.vertices.end(), src.vertices.begin(), src.vertices.end());
    for (std::uint32_t idx : src.indices) {
        dst.indices.push_back(base + idx);
    }
}

} // namespace

TwinMeshData MeshBuilder::build_box(geometry::Point3D min_pt,
                                    geometry::Point3D max_pt,
                                    ColorRgba color,
                                    std::uint64_t node_id) {
    TwinMeshData m;
    m.vertices.reserve(24U);
    m.indices.reserve(36U);
    const double x0 = std::min(min_pt.x, max_pt.x);
    const double x1 = std::max(min_pt.x, max_pt.x);
    const double y0 = std::min(min_pt.y, max_pt.y);
    const double y1 = std::max(min_pt.y, max_pt.y);
    const double z0 = std::min(min_pt.z, max_pt.z);
    const double z1 = std::max(min_pt.z, max_pt.z);

    // Top (+Z) & Bottom (-Z)
    append_quad(m, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, 0, 0, 1, color, node_id);
    append_quad(m, {x0, y1, z0}, {x1, y1, z0}, {x1, y0, z0}, {x0, y0, z0}, 0, 0, -1, color, node_id);
    // Front (-Y) & Back (+Y)
    append_quad(m, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, 0, -1, 0, color, node_id);
    append_quad(m, {x1, y1, z0}, {x0, y1, z0}, {x0, y1, z1}, {x1, y1, z1}, 0, 1, 0, color, node_id);
    // Left (-X) & Right (+X)
    append_quad(m, {x0, y1, z0}, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, -1, 0, 0, color, node_id);
    append_quad(m, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {x1, y0, z1}, 1, 0, 0, color, node_id);
    return m;
}

TwinMeshData MeshBuilder::build_floor_slab(const std::vector<geometry::Point2D>& footprint,
                                           double z_base_m,
                                           double thickness_m,
                                           ColorRgba color,
                                           std::uint64_t node_id) {
    if (footprint.size() < 3U) {
        return build_box({0.0, 0.0, z_base_m - thickness_m}, {10.0, 10.0, z_base_m}, color, node_id);
    }
    TwinMeshData m;
    double cx = 0.0;
    double cy = 0.0;
    for (const auto& p : footprint) {
        cx += p.x;
        cy += p.y;
    }
    cx /= static_cast<double>(footprint.size());
    cy /= static_cast<double>(footprint.size());

    const double z_bot = z_base_m - std::max(0.05, thickness_m);
    const std::uint32_t center_idx = 0U;
    m.vertices.push_back({static_cast<float>(cx), static_cast<float>(cy),
                          static_cast<float>(z_base_m), 0.0f, 0.0f, 1.0f, color, node_id});
    for (const auto& p : footprint) {
        m.vertices.push_back({static_cast<float>(p.x), static_cast<float>(p.y),
                              static_cast<float>(z_base_m), 0.0f, 0.0f, 1.0f, color, node_id});
    }
    const std::uint32_t n = static_cast<std::uint32_t>(footprint.size());
    for (std::uint32_t i = 0U; i < n; ++i) {
        const std::uint32_t a = 1U + i;
        const std::uint32_t b = 1U + ((i + 1U) % n);
        m.indices.push_back(center_idx);
        m.indices.push_back(a);
        m.indices.push_back(b);

        const auto& pa = footprint[i];
        const auto& pb = footprint[(i + 1U) % n];
        const double dx = pb.x - pa.x;
        const double dy = pb.y - pa.y;
        const double len = std::max(1e-6, std::sqrt(dx * dx + dy * dy));
        append_quad(m, {pa.x, pa.y, z_bot}, {pb.x, pb.y, z_bot}, {pb.x, pb.y, z_base_m},
                    {pa.x, pa.y, z_base_m}, static_cast<float>(dy / len),
                    static_cast<float>(-dx / len), 0.0f, color, node_id);
    }
    return m;
}

TwinMeshData MeshBuilder::build_room_floor(const std::vector<geometry::Point2D>& boundary,
                                           double z_base_m,
                                           ColorRgba color,
                                           std::uint64_t node_id) {
    return build_floor_slab(boundary, z_base_m + 0.02, 0.02, color, node_id);
}

std::vector<TwinMeshData> MeshBuilder::build_perimeter_walls(
    const std::vector<geometry::Point2D>& boundary,
    double z_base_m,
    double wall_height_m,
    double wall_thickness_m,
    ColorRgba color,
    std::uint64_t node_id) {
    std::vector<TwinMeshData> walls;
    if (boundary.size() < 2U) {
        return walls;
    }
    const double h = std::max(0.5, wall_height_m);
    const double half_t = std::max(0.05, wall_thickness_m) * 0.5;
    walls.reserve(boundary.size());
    for (std::size_t i = 0U; i < boundary.size(); ++i) {
        const auto& a = boundary[i];
        const auto& b = boundary[(i + 1U) % boundary.size()];
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double len = std::sqrt(dx * dx + dy * dy);
        if (len <= 1e-4) {
            continue;
        }
        const double nx = (-dy / len) * half_t;
        const double ny = (dx / len) * half_t;
        TwinMeshData w;
        const geometry::Point3D a0{a.x - nx, a.y - ny, z_base_m};
        const geometry::Point3D a1{a.x + nx, a.y + ny, z_base_m};
        const geometry::Point3D b0{b.x - nx, b.y - ny, z_base_m};
        const geometry::Point3D b1{b.x + nx, b.y + ny, z_base_m};
        const geometry::Point3D a0t{a0.x, a0.y, z_base_m + h};
        const geometry::Point3D a1t{a1.x, a1.y, z_base_m + h};
        const geometry::Point3D b0t{b0.x, b0.y, z_base_m + h};
        const geometry::Point3D b1t{b1.x, b1.y, z_base_m + h};
        append_quad(w, a0, b0, b0t, a0t, static_cast<float>(dy / len),
                    static_cast<float>(-dx / len), 0.0f, color, node_id);
        append_quad(w, b1, a1, a1t, b1t, static_cast<float>(-dy / len),
                    static_cast<float>(dx / len), 0.0f, color, node_id);
        append_quad(w, a0t, b0t, b1t, a1t, 0.0f, 0.0f, 1.0f, color, node_id);
        walls.push_back(std::move(w));
    }
    return walls;
}

TwinMeshData MeshBuilder::build_door_portal(geometry::Point2D center,
                                            double z_base_m,
                                            double width_m,
                                            double height_m,
                                            ColorRgba color,
                                            std::uint64_t node_id) {
    const double hw = std::max(0.4, width_m) * 0.5;
    const double h = std::max(1.8, height_m);
    return build_box({center.x - hw, center.y - 0.12, z_base_m},
                     {center.x + hw, center.y + 0.12, z_base_m + h}, color, node_id);
}

TwinMeshData MeshBuilder::build_window_opening(geometry::Point2D center,
                                               double z_base_m,
                                               double sill_height_m,
                                               double width_m,
                                               double height_m,
                                               ColorRgba color,
                                               std::uint64_t node_id) {
    const double hw = std::max(0.4, width_m) * 0.5;
    const double z0 = z_base_m + std::max(0.2, sill_height_m);
    return build_box({center.x - hw, center.y - 0.08, z0},
                     {center.x + hw, center.y + 0.08, z0 + std::max(0.5, height_m)}, color,
                     node_id);
}

TwinMeshData MeshBuilder::build_staircase(geometry::Point2D center,
                                          double z_base_m,
                                          double rise_height_m,
                                          double width_m,
                                          ColorRgba color,
                                          std::uint64_t node_id) {
    TwinMeshData stairs;
    constexpr int kSteps = 6;
    const double hw = std::max(0.8, width_m) * 0.5;
    const double step_d = 0.35;
    const double step_h = std::max(1.0, rise_height_m) / static_cast<double>(kSteps);
    for (int i = 0; i < kSteps; ++i) {
        const double y0 = center.y - (static_cast<double>(kSteps) * 0.5 * step_d) +
                          static_cast<double>(i) * step_d;
        const double z0 = z_base_m + static_cast<double>(i) * step_h;
        merge_mesh(stairs,
                   build_box({center.x - hw, y0, z_base_m},
                             {center.x + hw, y0 + step_d, z0 + step_h}, color, node_id));
    }
    return stairs;
}

TwinMeshData MeshBuilder::build_elevator_shaft(geometry::Point2D center,
                                               double z_base_m,
                                               double shaft_height_m,
                                               double width_m,
                                               double depth_m,
                                               ColorRgba color,
                                               std::uint64_t node_id) {
    const double hw = std::max(1.0, width_m) * 0.5;
    const double hd = std::max(1.0, depth_m) * 0.5;
    return build_box({center.x - hw, center.y - hd, z_base_m},
                     {center.x + hw, center.y + hd, z_base_m + std::max(2.0, shaft_height_m)},
                     color, node_id);
}

std::vector<TwinLineSegment> MeshBuilder::build_escape_route_lines(
    const std::vector<geometry::Point3D>& points,
    ColorRgba color,
    std::uint64_t node_id) {
    std::vector<TwinLineSegment> segs;
    if (points.size() < 2U) {
        return segs;
    }
    segs.reserve(points.size() - 1U);
    for (std::size_t i = 0U; i + 1U < points.size(); ++i) {
        segs.push_back(TwinLineSegment{points[i], points[i + 1U], color, node_id,
                                       layer_bit(TwinLayer::EscapeRoutes)});
    }
    return segs;
}

spatial::BoundingVolume MeshBuilder::compute_mesh_bounds(const TwinMeshData& mesh) noexcept {
    if (mesh.vertices.empty()) {
        return spatial::BoundingVolume{};
    }
    geometry::Point3D mn{mesh.vertices[0].x, mesh.vertices[0].y, mesh.vertices[0].z};
    geometry::Point3D mx = mn;
    for (const auto& v : mesh.vertices) {
        mn.x = std::min(mn.x, static_cast<double>(v.x));
        mn.y = std::min(mn.y, static_cast<double>(v.y));
        mn.z = std::min(mn.z, static_cast<double>(v.z));
        mx.x = std::max(mx.x, static_cast<double>(v.x));
        mx.y = std::max(mx.y, static_cast<double>(v.y));
        mx.z = std::max(mx.z, static_cast<double>(v.z));
    }
    return spatial::BoundingVolume::from_box(geometry::BoundingBox{mn, mx});
}

} // namespace firevision::digital_twin
