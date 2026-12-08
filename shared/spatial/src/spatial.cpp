#include "firevision/spatial/spatial_acceleration.hpp"

#include <algorithm>
#include <cmath>

namespace firevision::spatial {

double distance_squared(const geometry::Point3D& a, const geometry::Point3D& b) noexcept {
    const double dx = a.x - b.x;
    const double dy = a.y - b.y;
    const double dz = a.z - b.z;
    return (dx * dx) + (dy * dy) + (dz * dz);
}

double box_min_distance_squared(const geometry::BoundingBox& box,
                                const geometry::Point3D& pt) noexcept {
    double dist_sq = 0.0;
    if (pt.x < box.min_corner.x) {
        const double d = box.min_corner.x - pt.x;
        dist_sq += d * d;
    } else if (pt.x > box.max_corner.x) {
        const double d = pt.x - box.max_corner.x;
        dist_sq += d * d;
    }
    if (pt.y < box.min_corner.y) {
        const double d = box.min_corner.y - pt.y;
        dist_sq += d * d;
    } else if (pt.y > box.max_corner.y) {
        const double d = pt.y - box.max_corner.y;
        dist_sq += d * d;
    }
    if (pt.z < box.min_corner.z) {
        const double d = box.min_corner.z - pt.z;
        dist_sq += d * d;
    } else if (pt.z > box.max_corner.z) {
        const double d = pt.z - box.max_corner.z;
        dist_sq += d * d;
    }
    return dist_sq;
}

bool boxes_intersect(const geometry::BoundingBox& a, const geometry::BoundingBox& b) noexcept {
    return a.min_corner.x <= b.max_corner.x && a.max_corner.x >= b.min_corner.x &&
           a.min_corner.y <= b.max_corner.y && a.max_corner.y >= b.min_corner.y &&
           a.min_corner.z <= b.max_corner.z && a.max_corner.z >= b.min_corner.z;
}

BoundingVolume BoundingVolume::from_box(const geometry::BoundingBox& box) noexcept {
    BoundingVolume bv;
    bv.aabb = box;
    bv.center = geometry::Point3D{
        0.5 * (box.min_corner.x + box.max_corner.x),
        0.5 * (box.min_corner.y + box.max_corner.y),
        0.5 * (box.min_corner.z + box.max_corner.z)};
    bv.radius = std::sqrt(distance_squared(bv.center, box.max_corner));
    bv.valid = true;
    return bv;
}

BoundingVolume BoundingVolume::from_sphere(const geometry::Point3D& center_pt,
                                           double sphere_radius) noexcept {
    const double r = std::max(0.0, sphere_radius);
    BoundingVolume bv;
    bv.center = center_pt;
    bv.radius = r;
    bv.aabb = geometry::BoundingBox{
        geometry::Point3D{center_pt.x - r, center_pt.y - r, center_pt.z - r},
        geometry::Point3D{center_pt.x + r, center_pt.y + r, center_pt.z + r}};
    bv.valid = true;
    return bv;
}

BoundingVolume BoundingVolume::from_points(const std::vector<geometry::Point3D>& points) noexcept {
    if (points.empty()) {
        return BoundingVolume{};
    }
    geometry::BoundingBox box{points.front(), points.front()};
    for (std::size_t i = 1U; i < points.size(); ++i) {
        const auto& p = points[i];
        box.min_corner.x = std::min(box.min_corner.x, p.x);
        box.min_corner.y = std::min(box.min_corner.y, p.y);
        box.min_corner.z = std::min(box.min_corner.z, p.z);
        box.max_corner.x = std::max(box.max_corner.x, p.x);
        box.max_corner.y = std::max(box.max_corner.y, p.y);
        box.max_corner.z = std::max(box.max_corner.z, p.z);
    }
    return from_box(box);
}

bool BoundingVolume::contains(const geometry::Point3D& pt) const noexcept {
    return valid && aabb.contains(pt);
}

bool BoundingVolume::intersects(const geometry::BoundingBox& box) const noexcept {
    return valid && boxes_intersect(aabb, box);
}

bool BoundingVolume::intersects(const BoundingVolume& other) const noexcept {
    return valid && other.valid && boxes_intersect(aabb, other.aabb);
}

bool BoundingVolume::intersects_sphere(const geometry::Point3D& query_center,
                                       double query_radius) const noexcept {
    if (!valid || query_radius < 0.0) {
        return false;
    }
    return box_min_distance_squared(aabb, query_center) <= (query_radius * query_radius);
}

double BoundingVolume::min_distance_squared(const geometry::Point3D& pt) const noexcept {
    if (!valid) {
        return 0.0;
    }
    return box_min_distance_squared(aabb, pt);
}

BoundingVolume BoundingVolume::merged(const BoundingVolume& other) const noexcept {
    if (!valid) {
        return other;
    }
    if (!other.valid) {
        return *this;
    }
    return from_box(geometry::BoundingBox{
        geometry::Point3D{std::min(aabb.min_corner.x, other.aabb.min_corner.x),
                          std::min(aabb.min_corner.y, other.aabb.min_corner.y),
                          std::min(aabb.min_corner.z, other.aabb.min_corner.z)},
        geometry::Point3D{std::max(aabb.max_corner.x, other.aabb.max_corner.x),
                          std::max(aabb.max_corner.y, other.aabb.max_corner.y),
                          std::max(aabb.max_corner.z, other.aabb.max_corner.z)}});
}

SpatialSelectionDecision SpatialIndexSelector::select(const SpatialDatasetProfile& profile) {
    if (profile.workload == SpatialWorkloadHint::UniformGrid) {
        return SpatialSelectionDecision{
            SpatialIndexKind::Grid,
            "Uniform grid workload uses O(1) hashed cell lookup GridIndex"};
    }
    if (profile.workload == SpatialWorkloadHint::FrequentKNN) {
        return SpatialSelectionDecision{
            SpatialIndexKind::KDTree,
            "Nearest-neighbor workload selects balanced widest-axis KDTree"};
    }

    const double z_span = profile.volume.valid
                              ? (profile.volume.aabb.max_corner.z - profile.volume.aabb.min_corner.z)
                              : 0.0;
    const bool planar = z_span <= 3.5;

    if (planar) {
        return SpatialSelectionDecision{
            SpatialIndexKind::QuadTree,
            "Planar 2D XY distribution selects hierarchical QuadTree"};
    }
    return SpatialSelectionDecision{
        SpatialIndexKind::Octree,
        "Multi-floor 3D volumetric distribution selects Octree"};
}

} // namespace firevision::spatial
