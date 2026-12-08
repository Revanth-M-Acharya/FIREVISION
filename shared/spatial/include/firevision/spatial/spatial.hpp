#ifndef FIREVISION_SPATIAL_SPATIAL_HPP
#define FIREVISION_SPATIAL_SPATIAL_HPP

#include <cstddef>
#include <cstdint>
#include <vector>

#include "firevision/geometry/geometry.hpp"

namespace firevision::spatial {

/**
 * @brief Generic spatial query descriptor.
 */
struct SpatialQuery {
    geometry::Point3D center{};
    units::Distance radius{};
    std::size_t max_results{0U};
};

/**
 * @brief Abstract nearest-neighbor query interface.
 */
template <typename ItemId = std::uint64_t>
class NearestNeighbor {
public:
    virtual ~NearestNeighbor() = default;
    [[nodiscard]] virtual std::vector<ItemId> find_nearest(
        const geometry::Point3D& target, std::size_t k) const = 0;
};

/**
 * @brief Abstract bounding-box region query interface.
 */
template <typename ItemId = std::uint64_t>
class RegionQuery {
public:
    virtual ~RegionQuery() = default;
    [[nodiscard]] virtual std::vector<ItemId> query_region(
        const geometry::BoundingBox& region) const = 0;
};

/**
 * @brief Base spatial index interface (architecture only; no search algorithms).
 */
template <typename ItemId = std::uint64_t>
class SpatialIndex : public NearestNeighbor<ItemId>, public RegionQuery<ItemId> {
public:
    ~SpatialIndex() override = default;
    virtual void insert(ItemId id, const geometry::Point3D& position) = 0;
    virtual void clear() noexcept = 0;
    [[nodiscard]] virtual std::size_t size() const noexcept = 0;
};

/**
 * @brief Discrete uniform grid spatial index interface.
 */
template <typename ItemId = std::uint64_t>
class GridIndex : public SpatialIndex<ItemId> {
public:
    ~GridIndex() override = default;
    [[nodiscard]] virtual geometry::GridCoordinate to_cell(
        const geometry::Point3D& position) const noexcept = 0;
};

template <typename ItemId = std::uint64_t>
class KDTree : public SpatialIndex<ItemId> {
public:
    ~KDTree() override = default;
};

template <typename ItemId = std::uint64_t>
class QuadTree : public SpatialIndex<ItemId> {
public:
    ~QuadTree() override = default;
};

template <typename ItemId = std::uint64_t>
class Octree : public SpatialIndex<ItemId> {
public:
    ~Octree() override = default;
};

} // namespace firevision::spatial

#endif // FIREVISION_SPATIAL_SPATIAL_HPP
