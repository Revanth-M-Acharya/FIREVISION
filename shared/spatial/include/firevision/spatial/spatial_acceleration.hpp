#ifndef FIREVISION_SPATIAL_SPATIAL_ACCELERATION_HPP
#define FIREVISION_SPATIAL_SPATIAL_ACCELERATION_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "firevision/geometry/geometry.hpp"
#include "firevision/spatial/spatial.hpp"

namespace firevision::spatial {

/**
 * @brief Combined 3D axis-aligned bounding box and bounding sphere primitive.
 */
struct BoundingVolume {
    geometry::BoundingBox aabb{};
    geometry::Point3D center{};
    double radius{0.0};
    bool valid{false};

    [[nodiscard]] static BoundingVolume from_box(const geometry::BoundingBox& box) noexcept;
    [[nodiscard]] static BoundingVolume from_sphere(const geometry::Point3D& center,
                                                    double radius) noexcept;
    [[nodiscard]] static BoundingVolume from_points(
        const std::vector<geometry::Point3D>& points) noexcept;

    [[nodiscard]] bool contains(const geometry::Point3D& pt) const noexcept;
    [[nodiscard]] bool intersects(const geometry::BoundingBox& box) const noexcept;
    [[nodiscard]] bool intersects(const BoundingVolume& other) const noexcept;
    [[nodiscard]] bool intersects_sphere(const geometry::Point3D& query_center,
                                         double query_radius) const noexcept;
    [[nodiscard]] double min_distance_squared(const geometry::Point3D& pt) const noexcept;
    [[nodiscard]] BoundingVolume merged(const BoundingVolume& other) const noexcept;
};

[[nodiscard]] double distance_squared(const geometry::Point3D& a,
                                      const geometry::Point3D& b) noexcept;
[[nodiscard]] double box_min_distance_squared(const geometry::BoundingBox& box,
                                              const geometry::Point3D& pt) noexcept;
[[nodiscard]] bool boxes_intersect(const geometry::BoundingBox& a,
                                   const geometry::BoundingBox& b) noexcept;

enum class SpatialIndexKind : std::uint8_t {
    Grid = 0U,
    KDTree = 1U,
    QuadTree = 2U,
    Octree = 3U
};

[[nodiscard]] constexpr const char* to_string(SpatialIndexKind kind) noexcept {
    switch (kind) {
        case SpatialIndexKind::Grid: return "Grid";
        case SpatialIndexKind::KDTree: return "KDTree";
        case SpatialIndexKind::QuadTree: return "QuadTree";
        case SpatialIndexKind::Octree: return "Octree";
    }
    return "KDTree";
}

enum class SpatialWorkloadHint : std::uint8_t {
    Balanced = 0U,
    FrequentKNN = 1U,
    FrequentRegion = 2U,
    UniformGrid = 3U
};

struct SpatialDatasetProfile {
    std::size_t item_count{0U};
    BoundingVolume volume{};
    SpatialWorkloadHint workload{SpatialWorkloadHint::Balanced};
    double cell_size_m{4.0};
};

struct SpatialSelectionDecision {
    SpatialIndexKind kind{SpatialIndexKind::KDTree};
    std::string rationale{};
};

/**
 * @brief Selects the optimal spatial acceleration structure for a dataset profile.
 */
class SpatialIndexSelector final {
public:
    [[nodiscard]] static SpatialSelectionDecision select(const SpatialDatasetProfile& profile);
};

namespace detail {

template <typename T>
struct IsStdVector : std::false_type {};

template <typename Elem, typename Alloc>
struct IsStdVector<std::vector<Elem, Alloc>> : std::true_type {};

template <typename T>
[[nodiscard]] T clone_cache_value(const T& src) {
    if constexpr (IsStdVector<T>::value) {
        using Elem = typename T::value_type;
        T out;
        const std::size_t n = src.size();
        constexpr std::size_t kMaxSafe =
            static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max()) / sizeof(Elem);
        if (n > 0U && n <= kMaxSafe) {
            out.reserve(n);
            for (std::size_t i = 0U; i < n; ++i) {
                out.push_back(src[i]);
            }
        }
        return out;
    } else {
        return src;
    }
}

template <typename ItemId>
struct SpatialEntry {
    ItemId id{};
    geometry::Point3D position{};
};

template <typename ItemId>
struct NeighborCandidate {
    double dist_sq{0.0};
    ItemId id{};
};

template <typename ItemId>
struct CandidateWorseComparator {
    bool operator()(const NeighborCandidate<ItemId>& a,
                    const NeighborCandidate<ItemId>& b) const noexcept {
        if (a.dist_sq != b.dist_sq) {
            return a.dist_sq < b.dist_sq; // max-heap puts farthest at top
        }
        return a.id < b.id; // larger ID evicted first on tie
    }
};

template <typename ItemId>
void push_knn_candidate(
    std::priority_queue<NeighborCandidate<ItemId>,
                        std::vector<NeighborCandidate<ItemId>>,
                        CandidateWorseComparator<ItemId>>& heap,
    std::size_t k,
    ItemId id,
    double d_sq) {
    if (k == 0U) {
        return;
    }
    if (heap.size() < k) {
        heap.push(NeighborCandidate<ItemId>{d_sq, id});
        return;
    }
    const auto& top = heap.top();
    if (d_sq < top.dist_sq || (d_sq == top.dist_sq && id < top.id)) {
        heap.pop();
        heap.push(NeighborCandidate<ItemId>{d_sq, id});
    }
}

template <typename ItemId>
double current_knn_cutoff(
    const std::priority_queue<NeighborCandidate<ItemId>,
                              std::vector<NeighborCandidate<ItemId>>,
                              CandidateWorseComparator<ItemId>>& heap,
    std::size_t k) noexcept {
    if (heap.size() < k) {
        return std::numeric_limits<double>::infinity();
    }
    return heap.top().dist_sq;
}

template <typename ItemId>
std::vector<ItemId> finalize_knn_heap(
    std::priority_queue<NeighborCandidate<ItemId>,
                        std::vector<NeighborCandidate<ItemId>>,
                        CandidateWorseComparator<ItemId>>& heap) {
    std::vector<NeighborCandidate<ItemId>> ordered;
    ordered.reserve(heap.size());
    while (!heap.empty()) {
        ordered.push_back(heap.top());
        heap.pop();
    }
    std::sort(ordered.begin(), ordered.end(),
              [](const NeighborCandidate<ItemId>& a, const NeighborCandidate<ItemId>& b) {
                  if (a.dist_sq != b.dist_sq) {
                      return a.dist_sq < b.dist_sq;
                  }
                  return a.id < b.id;
              });
    std::vector<ItemId> ids;
    ids.reserve(ordered.size());
    for (const auto& c : ordered) {
        ids.push_back(c.id);
    }
    return ids;
}

} // namespace detail

/**
 * @brief Hash-backed 3D uniform spatial grid implementing GridIndex<ItemId>.
 */
template <typename ItemId = std::uint64_t>
class ConcreteGridIndex final : public GridIndex<ItemId> {
public:
    explicit ConcreteGridIndex(double cell_size_m = 4.0) noexcept
        : cell_size_m_(cell_size_m > 0.05 ? cell_size_m : 4.0) {}

    [[nodiscard]] geometry::GridCoordinate to_cell(
        const geometry::Point3D& position) const noexcept override {
        return geometry::GridCoordinate{
            static_cast<std::int32_t>(std::floor(position.x / cell_size_m_)),
            static_cast<std::int32_t>(std::floor(position.y / cell_size_m_)),
            static_cast<std::int32_t>(std::floor(position.z / cell_size_m_))};
    }

    void insert(ItemId id, const geometry::Point3D& position) override {
        const geometry::GridCoordinate cell = to_cell(position);
        const std::size_t idx = items_.size();
        items_.push_back(detail::SpatialEntry<ItemId>{id, position});
        cells_[CellKey{cell.ix, cell.iy, cell.iz}].push_back(idx);
        has_bounds_ = true;
        if (idx == 0U) {
            min_cell_ = cell;
            max_cell_ = cell;
        } else {
            min_cell_.ix = std::min(min_cell_.ix, cell.ix);
            min_cell_.iy = std::min(min_cell_.iy, cell.iy);
            min_cell_.iz = std::min(min_cell_.iz, cell.iz);
            max_cell_.ix = std::max(max_cell_.ix, cell.ix);
            max_cell_.iy = std::max(max_cell_.iy, cell.iy);
            max_cell_.iz = std::max(max_cell_.iz, cell.iz);
        }
    }

    void clear() noexcept override {
        items_.clear();
        cells_.clear();
        has_bounds_ = false;
    }

    [[nodiscard]] std::size_t size() const noexcept override { return items_.size(); }

    [[nodiscard]] std::vector<ItemId> query_region(
        const geometry::BoundingBox& region) const override {
        std::vector<ItemId> out;
        if (!has_bounds_ || region.max_corner.x < region.min_corner.x ||
            region.max_corner.y < region.min_corner.y ||
            region.max_corner.z < region.min_corner.z) {
            return out;
        }

        const geometry::GridCoordinate cmin = to_cell(region.min_corner);
        const geometry::GridCoordinate cmax = to_cell(region.max_corner);
        const std::int32_t x0 = std::max(cmin.ix, min_cell_.ix);
        const std::int32_t x1 = std::min(cmax.ix, max_cell_.ix);
        const std::int32_t y0 = std::max(cmin.iy, min_cell_.iy);
        const std::int32_t y1 = std::min(cmax.iy, max_cell_.iy);
        const std::int32_t z0 = std::max(cmin.iz, min_cell_.iz);
        const std::int32_t z1 = std::min(cmax.iz, max_cell_.iz);

        if (x0 > x1 || y0 > y1 || z0 > z1) {
            return out;
        }

        const std::uint64_t span_cells =
            static_cast<std::uint64_t>(x1 - x0 + 1) *
            static_cast<std::uint64_t>(y1 - y0 + 1) *
            static_cast<std::uint64_t>(z1 - z0 + 1);

        if (span_cells <= static_cast<std::uint64_t>(cells_.size()) * 2ULL + 16ULL) {
            for (std::int32_t ix = x0; ix <= x1; ++ix) {
                for (std::int32_t iy = y0; iy <= y1; ++iy) {
                    for (std::int32_t iz = z0; iz <= z1; ++iz) {
                        const auto it = cells_.find(CellKey{ix, iy, iz});
                        if (it == cells_.end()) {
                            continue;
                        }
                        for (const std::size_t idx : it->second) {
                            if (region.contains(items_[idx].position)) {
                                out.push_back(items_[idx].id);
                            }
                        }
                    }
                }
            }
        } else {
            for (const auto& kv : cells_) {
                if (kv.first.ix < x0 || kv.first.ix > x1 ||
                    kv.first.iy < y0 || kv.first.iy > y1 ||
                    kv.first.iz < z0 || kv.first.iz > z1) {
                    continue;
                }
                for (const std::size_t idx : kv.second) {
                    if (region.contains(items_[idx].position)) {
                        out.push_back(items_[idx].id);
                    }
                }
            }
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    [[nodiscard]] std::vector<ItemId> query_radius(const geometry::Point3D& center,
                                                   double radius_m) const {
        if (radius_m < 0.0 || !has_bounds_) {
            return {};
        }
        const geometry::BoundingBox box{
            geometry::Point3D{center.x - radius_m, center.y - radius_m, center.z - radius_m},
            geometry::Point3D{center.x + radius_m, center.y + radius_m, center.z + radius_m}};
        const std::vector<ItemId> candidates = query_region(box);
        const double r_sq = radius_m * radius_m;
        // Map via cell scan is already small; re-check exact Euclidean radius
        std::vector<ItemId> out;
        out.reserve(candidates.size());
        const geometry::GridCoordinate cmin = to_cell(box.min_corner);
        const geometry::GridCoordinate cmax = to_cell(box.max_corner);
        const std::int32_t x0 = std::max(cmin.ix, min_cell_.ix);
        const std::int32_t x1 = std::min(cmax.ix, max_cell_.ix);
        const std::int32_t y0 = std::max(cmin.iy, min_cell_.iy);
        const std::int32_t y1 = std::min(cmax.iy, max_cell_.iy);
        const std::int32_t z0 = std::max(cmin.iz, min_cell_.iz);
        const std::int32_t z1 = std::min(cmax.iz, max_cell_.iz);
        for (std::int32_t ix = x0; ix <= x1; ++ix) {
            for (std::int32_t iy = y0; iy <= y1; ++iy) {
                for (std::int32_t iz = z0; iz <= z1; ++iz) {
                    const auto it = cells_.find(CellKey{ix, iy, iz});
                    if (it == cells_.end()) {
                        continue;
                    }
                    for (const std::size_t idx : it->second) {
                        if (distance_squared(items_[idx].position, center) <= r_sq) {
                            out.push_back(items_[idx].id);
                        }
                    }
                }
            }
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    [[nodiscard]] std::vector<ItemId> find_nearest(const geometry::Point3D& target,
                                                   std::size_t k) const override {
        if (!has_bounds_ || k == 0U || items_.empty()) {
            return {};
        }

        struct CellCand {
            double min_dist_sq{0.0};
            CellKey key{};
            bool operator>(const CellCand& o) const noexcept {
                return min_dist_sq > o.min_dist_sq;
            }
        };

        std::priority_queue<CellCand, std::vector<CellCand>, std::greater<CellCand>> cell_pq;
        for (const auto& kv : cells_) {
            const geometry::BoundingBox cbox = cell_box(kv.first);
            cell_pq.push(CellCand{box_min_distance_squared(cbox, target), kv.first});
        }

        std::priority_queue<detail::NeighborCandidate<ItemId>,
                            std::vector<detail::NeighborCandidate<ItemId>>,
                            detail::CandidateWorseComparator<ItemId>>
            best;

        while (!cell_pq.empty()) {
            const CellCand top = cell_pq.top();
            cell_pq.pop();
            if (best.size() >= k && top.min_dist_sq > best.top().dist_sq) {
                break;
            }
            const auto it = cells_.find(top.key);
            if (it == cells_.end()) {
                continue;
            }
            for (const std::size_t idx : it->second) {
                const double d_sq = distance_squared(items_[idx].position, target);
                detail::push_knn_candidate(best, k, items_[idx].id, d_sq);
            }
        }
        return detail::finalize_knn_heap(best);
    }

private:
    struct CellKey {
        std::int32_t ix{0};
        std::int32_t iy{0};
        std::int32_t iz{0};
        bool operator==(const CellKey& o) const noexcept {
            return ix == o.ix && iy == o.iy && iz == o.iz;
        }
    };

    struct CellHash {
        std::size_t operator()(const CellKey& k) const noexcept {
            const std::uint64_t h1 = static_cast<std::uint64_t>(static_cast<std::uint32_t>(k.ix));
            const std::uint64_t h2 = static_cast<std::uint64_t>(static_cast<std::uint32_t>(k.iy));
            const std::uint64_t h3 = static_cast<std::uint64_t>(static_cast<std::uint32_t>(k.iz));
            std::uint64_t mix = (h1 * 73856093ULL) ^ (h2 * 19349663ULL) ^ (h3 * 83492791ULL);
            return static_cast<std::size_t>(mix);
        }
    };

    [[nodiscard]] geometry::BoundingBox cell_box(const CellKey& k) const noexcept {
        const double x0 = static_cast<double>(k.ix) * cell_size_m_;
        const double y0 = static_cast<double>(k.iy) * cell_size_m_;
        const double z0 = static_cast<double>(k.iz) * cell_size_m_;
        return geometry::BoundingBox{
            geometry::Point3D{x0, y0, z0},
            geometry::Point3D{x0 + cell_size_m_, y0 + cell_size_m_, z0 + cell_size_m_}};
    }

    double cell_size_m_{4.0};
    bool has_bounds_{false};
    geometry::GridCoordinate min_cell_{};
    geometry::GridCoordinate max_cell_{};
    std::vector<detail::SpatialEntry<ItemId>> items_{};
    std::unordered_map<CellKey, std::vector<std::size_t>, CellHash> cells_{};
};

/**
 * @brief Balanced widest-axis 3D KD-Tree implementing KDTree<ItemId>.
 */
template <typename ItemId = std::uint64_t>
class ConcreteKDTree final : public KDTree<ItemId> {
public:
    void insert(ItemId id, const geometry::Point3D& position) override {
        items_.push_back(detail::SpatialEntry<ItemId>{id, position});
        dirty_ = true;
    }

    void clear() noexcept override {
        items_.clear();
        nodes_.clear();
        indices_.clear();
        root_ = kInvalidNode;
        dirty_ = false;
    }

    [[nodiscard]] std::size_t size() const noexcept override { return items_.size(); }

    void rebuild() const {
        nodes_.clear();
        indices_.resize(items_.size());
        for (std::size_t i = 0U; i < items_.size(); ++i) {
            indices_[i] = i;
        }
        if (!items_.empty()) {
            nodes_.reserve(items_.size());
            root_ = build_recursive(0U, items_.size());
        } else {
            root_ = kInvalidNode;
        }
        dirty_ = false;
    }

    [[nodiscard]] std::vector<ItemId> find_nearest(const geometry::Point3D& target,
                                                   std::size_t k) const override {
        if (k == 0U || items_.empty()) {
            return {};
        }
        ensure_built();
        std::priority_queue<detail::NeighborCandidate<ItemId>,
                            std::vector<detail::NeighborCandidate<ItemId>>,
                            detail::CandidateWorseComparator<ItemId>>
            best;
        knn_recursive(root_, target, k, best);
        return detail::finalize_knn_heap(best);
    }

    [[nodiscard]] std::vector<ItemId> query_region(
        const geometry::BoundingBox& region) const override {
        std::vector<ItemId> out;
        if (items_.empty()) {
            return out;
        }
        ensure_built();
        region_recursive(root_, region, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    [[nodiscard]] std::vector<ItemId> query_radius(const geometry::Point3D& center,
                                                   double radius_m) const {
        std::vector<ItemId> out;
        if (radius_m < 0.0 || items_.empty()) {
            return out;
        }
        ensure_built();
        radius_recursive(root_, center, radius_m * radius_m, out);
        std::sort(out.begin(), out.end());
        return out;
    }

private:
    static constexpr std::size_t kInvalidNode = std::numeric_limits<std::size_t>::max();

    struct Node {
        std::size_t item_idx{0U};
        std::uint8_t axis{0U};
        std::size_t left{kInvalidNode};
        std::size_t right{kInvalidNode};
        geometry::BoundingBox subtree_box{};
    };

    [[nodiscard]] static double coord(const geometry::Point3D& pt, std::uint8_t axis) noexcept {
        if (axis == 0U) return pt.x;
        if (axis == 1U) return pt.y;
        return pt.z;
    }

    std::size_t build_recursive(std::size_t begin, std::size_t end) const {
        if (begin >= end) {
            return kInvalidNode;
        }
        geometry::BoundingBox box{items_[indices_[begin]].position,
                                  items_[indices_[begin]].position};
        for (std::size_t i = begin + 1U; i < end; ++i) {
            const auto& p = items_[indices_[i]].position;
            box.min_corner.x = std::min(box.min_corner.x, p.x);
            box.min_corner.y = std::min(box.min_corner.y, p.y);
            box.min_corner.z = std::min(box.min_corner.z, p.z);
            box.max_corner.x = std::max(box.max_corner.x, p.x);
            box.max_corner.y = std::max(box.max_corner.y, p.y);
            box.max_corner.z = std::max(box.max_corner.z, p.z);
        }

        const double sx = box.max_corner.x - box.min_corner.x;
        const double sy = box.max_corner.y - box.min_corner.y;
        const double sz = box.max_corner.z - box.min_corner.z;
        std::uint8_t axis = 0U;
        if (sy >= sx && sy >= sz) {
            axis = 1U;
        } else if (sz >= sx && sz >= sy) {
            axis = 2U;
        }

        const std::size_t mid = begin + (end - begin) / 2U;
        std::nth_element(
            indices_.begin() + static_cast<std::ptrdiff_t>(begin),
            indices_.begin() + static_cast<std::ptrdiff_t>(mid),
            indices_.begin() + static_cast<std::ptrdiff_t>(end),
            [&](std::size_t a, std::size_t b) {
                return coord(items_[a].position, axis) < coord(items_[b].position, axis);
            });

        const std::size_t node_idx = nodes_.size();
        nodes_.push_back(Node{indices_[mid], axis, kInvalidNode, kInvalidNode, box});
        const std::size_t l = build_recursive(begin, mid);
        const std::size_t r = build_recursive(mid + 1U, end);
        nodes_[node_idx].left = l;
        nodes_[node_idx].right = r;
        return node_idx;
    }

    void knn_recursive(
        std::size_t node_idx,
        const geometry::Point3D& target,
        std::size_t k,
        std::priority_queue<detail::NeighborCandidate<ItemId>,
                            std::vector<detail::NeighborCandidate<ItemId>>,
                            detail::CandidateWorseComparator<ItemId>>& best) const {
        if (node_idx == kInvalidNode) {
            return;
        }
        const Node& node = nodes_[node_idx];
        if (best.size() >= k &&
            box_min_distance_squared(node.subtree_box, target) > best.top().dist_sq) {
            return;
        }

        const auto& entry = items_[node.item_idx];
        detail::push_knn_candidate(best, k, entry.id, distance_squared(entry.position, target));

        const double delta = coord(target, node.axis) - coord(entry.position, node.axis);
        const std::size_t first = (delta <= 0.0) ? node.left : node.right;
        const std::size_t second = (delta <= 0.0) ? node.right : node.left;

        knn_recursive(first, target, k, best);
        if (best.size() < k || (delta * delta) <= best.top().dist_sq) {
            knn_recursive(second, target, k, best);
        }
    }

    void region_recursive(std::size_t node_idx,
                          const geometry::BoundingBox& region,
                          std::vector<ItemId>& out) const {
        if (node_idx == kInvalidNode) {
            return;
        }
        const Node& node = nodes_[node_idx];
        if (!boxes_intersect(node.subtree_box, region)) {
            return;
        }
        const auto& entry = items_[node.item_idx];
        if (region.contains(entry.position)) {
            out.push_back(entry.id);
        }
        region_recursive(node.left, region, out);
        region_recursive(node.right, region, out);
    }

    void radius_recursive(std::size_t node_idx,
                          const geometry::Point3D& center,
                          double r_sq,
                          std::vector<ItemId>& out) const {
        if (node_idx == kInvalidNode) {
            return;
        }
        const Node& node = nodes_[node_idx];
        if (box_min_distance_squared(node.subtree_box, center) > r_sq) {
            return;
        }
        const auto& entry = items_[node.item_idx];
        if (distance_squared(entry.position, center) <= r_sq) {
            out.push_back(entry.id);
        }
        radius_recursive(node.left, center, r_sq, out);
        radius_recursive(node.right, center, r_sq, out);
    }

    void ensure_built() const {
        std::lock_guard<std::mutex> lock(build_mutex_);
        if (dirty_) {
            rebuild();
        }
    }

    mutable std::mutex build_mutex_{};
    std::vector<detail::SpatialEntry<ItemId>> items_{};
    mutable std::vector<Node> nodes_{};
    mutable std::vector<std::size_t> indices_{};
    mutable std::size_t root_{kInvalidNode};
    mutable bool dirty_{false};
};

/**
 * @brief Planar XY QuadTree (storing full 3D point coordinates) implementing QuadTree<ItemId>.
 */
template <typename ItemId = std::uint64_t>
class ConcreteQuadTree final : public QuadTree<ItemId> {
public:
    static constexpr std::size_t kLeafCapacity = 8U;
    static constexpr std::size_t kMaxDepth = 12U;

    void insert(ItemId id, const geometry::Point3D& position) override {
        items_.push_back(detail::SpatialEntry<ItemId>{id, position});
        dirty_ = true;
    }

    void clear() noexcept override {
        items_.clear();
        nodes_.clear();
        dirty_ = false;
    }

    [[nodiscard]] std::size_t size() const noexcept override { return items_.size(); }

    void rebuild() const {
        nodes_.clear();
        if (items_.empty()) {
            dirty_ = false;
            return;
        }
        geometry::BoundingBox bounds{items_[0].position, items_[0].position};
        for (std::size_t i = 1U; i < items_.size(); ++i) {
            const auto& p = items_[i].position;
            bounds.min_corner.x = std::min(bounds.min_corner.x, p.x);
            bounds.min_corner.y = std::min(bounds.min_corner.y, p.y);
            bounds.min_corner.z = std::min(bounds.min_corner.z, p.z);
            bounds.max_corner.x = std::max(bounds.max_corner.x, p.x);
            bounds.max_corner.y = std::max(bounds.max_corner.y, p.y);
            bounds.max_corner.z = std::max(bounds.max_corner.z, p.z);
        }
        // Small epsilon pad prevents boundary point misses on max corner
        bounds.max_corner.x += 1e-6;
        bounds.max_corner.y += 1e-6;
        bounds.max_corner.z += 1e-6;

        nodes_.push_back(Node{bounds});
        for (std::size_t i = 0U; i < items_.size(); ++i) {
            insert_into_node(0U, i, 0U);
        }
        dirty_ = false;
    }

    [[nodiscard]] std::vector<ItemId> find_nearest(const geometry::Point3D& target,
                                                   std::size_t k) const override {
        if (k == 0U || items_.empty()) {
            return {};
        }
        ensure_built();
        struct NodeCand {
            double dist_sq{0.0};
            std::size_t node_idx{0U};
            bool operator>(const NodeCand& o) const noexcept { return dist_sq > o.dist_sq; }
        };
        std::priority_queue<NodeCand, std::vector<NodeCand>, std::greater<NodeCand>> pq;
        pq.push(NodeCand{box_min_distance_squared(nodes_[0].bounds, target), 0U});

        std::priority_queue<detail::NeighborCandidate<ItemId>,
                            std::vector<detail::NeighborCandidate<ItemId>>,
                            detail::CandidateWorseComparator<ItemId>>
            best;

        while (!pq.empty()) {
            const NodeCand cur = pq.top();
            pq.pop();
            if (best.size() >= k && cur.dist_sq > best.top().dist_sq) {
                break;
            }
            const Node& node = nodes_[cur.node_idx];
            if (!node.is_split) {
                for (const std::size_t idx : node.item_indices) {
                    detail::push_knn_candidate(
                        best, k, items_[idx].id, distance_squared(items_[idx].position, target));
                }
            } else {
                for (std::size_t c = 0U; c < 4U; ++c) {
                    const std::size_t ch = node.children[c];
                    const double d_sq = box_min_distance_squared(nodes_[ch].bounds, target);
                    if (best.size() < k || d_sq <= best.top().dist_sq) {
                        pq.push(NodeCand{d_sq, ch});
                    }
                }
            }
        }
        return detail::finalize_knn_heap(best);
    }

    [[nodiscard]] std::vector<ItemId> query_region(
        const geometry::BoundingBox& region) const override {
        std::vector<ItemId> out;
        if (items_.empty()) {
            return out;
        }
        ensure_built();
        query_region_node(0U, region, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    [[nodiscard]] std::vector<ItemId> query_radius(const geometry::Point3D& center,
                                                   double radius_m) const {
        std::vector<ItemId> out;
        if (radius_m < 0.0 || items_.empty()) {
            return out;
        }
        ensure_built();
        query_radius_node(0U, center, radius_m * radius_m, out);
        std::sort(out.begin(), out.end());
        return out;
    }

private:
    struct Node {
        geometry::BoundingBox bounds{};
        std::array<std::size_t, 4U> children{0U, 0U, 0U, 0U};
        std::vector<std::size_t> item_indices{};
        bool is_split{false};
    };

    [[nodiscard]] std::size_t child_quadrant(const geometry::BoundingBox& b,
                                             const geometry::Point3D& p) const noexcept {
        const double mx = 0.5 * (b.min_corner.x + b.max_corner.x);
        const double my = 0.5 * (b.min_corner.y + b.max_corner.y);
        const std::size_t qx = (p.x >= mx) ? 1U : 0U;
        const std::size_t qy = (p.y >= my) ? 2U : 0U;
        return qx | qy;
    }

    void split_node(std::size_t node_idx) const {
        const geometry::BoundingBox b = nodes_[node_idx].bounds;
        const double mx = 0.5 * (b.min_corner.x + b.max_corner.x);
        const double my = 0.5 * (b.min_corner.y + b.max_corner.y);
        const double z0 = b.min_corner.z;
        const double z1 = b.max_corner.z;

        const std::array<geometry::BoundingBox, 4U> qboxes = {{
            geometry::BoundingBox{{b.min_corner.x, b.min_corner.y, z0}, {mx, my, z1}},
            geometry::BoundingBox{{mx, b.min_corner.y, z0}, {b.max_corner.x, my, z1}},
            geometry::BoundingBox{{b.min_corner.x, my, z0}, {mx, b.max_corner.y, z1}},
            geometry::BoundingBox{{mx, my, z0}, {b.max_corner.x, b.max_corner.y, z1}},
        }};

        for (std::size_t c = 0U; c < 4U; ++c) {
            const std::size_t child_idx = nodes_.size();
            nodes_[node_idx].children[c] = child_idx;
            nodes_.push_back(Node{qboxes[c]});
        }
        nodes_[node_idx].is_split = true;

        std::vector<std::size_t> existing = std::move(nodes_[node_idx].item_indices);
        nodes_[node_idx].item_indices.clear();
        for (const std::size_t idx : existing) {
            const std::size_t q = child_quadrant(b, items_[idx].position);
            nodes_[nodes_[node_idx].children[q]].item_indices.push_back(idx);
        }
    }

    void insert_into_node(std::size_t node_idx, std::size_t item_idx, std::size_t depth) const {
        if (!nodes_[node_idx].is_split) {
            if (nodes_[node_idx].item_indices.size() < kLeafCapacity || depth >= kMaxDepth) {
                nodes_[node_idx].item_indices.push_back(item_idx);
                return;
            }
            split_node(node_idx);
        }
        const std::size_t q = child_quadrant(nodes_[node_idx].bounds, items_[item_idx].position);
        insert_into_node(nodes_[node_idx].children[q], item_idx, depth + 1U);
    }

    void query_region_node(std::size_t node_idx,
                           const geometry::BoundingBox& region,
                           std::vector<ItemId>& out) const {
        const Node& node = nodes_[node_idx];
        if (!boxes_intersect(node.bounds, region)) {
            return;
        }
        if (!node.is_split) {
            for (const std::size_t idx : node.item_indices) {
                if (region.contains(items_[idx].position)) {
                    out.push_back(items_[idx].id);
                }
            }
            return;
        }
        for (std::size_t c = 0U; c < 4U; ++c) {
            query_region_node(node.children[c], region, out);
        }
    }

    void query_radius_node(std::size_t node_idx,
                           const geometry::Point3D& center,
                           double r_sq,
                           std::vector<ItemId>& out) const {
        const Node& node = nodes_[node_idx];
        if (box_min_distance_squared(node.bounds, center) > r_sq) {
            return;
        }
        if (!node.is_split) {
            for (const std::size_t idx : node.item_indices) {
                if (distance_squared(items_[idx].position, center) <= r_sq) {
                    out.push_back(items_[idx].id);
                }
            }
            return;
        }
        for (std::size_t c = 0U; c < 4U; ++c) {
            query_radius_node(node.children[c], center, r_sq, out);
        }
    }

    void ensure_built() const {
        std::lock_guard<std::mutex> lock(build_mutex_);
        if (dirty_) {
            rebuild();
        }
    }

    mutable std::mutex build_mutex_{};
    std::vector<detail::SpatialEntry<ItemId>> items_{};
    mutable std::vector<Node> nodes_{};
    mutable bool dirty_{false};
};

/**
 * @brief Volumetric 3D Octree implementing Octree<ItemId>.
 */
template <typename ItemId = std::uint64_t>
class ConcreteOctree final : public Octree<ItemId> {
public:
    static constexpr std::size_t kLeafCapacity = 8U;
    static constexpr std::size_t kMaxDepth = 10U;

    void insert(ItemId id, const geometry::Point3D& position) override {
        items_.push_back(detail::SpatialEntry<ItemId>{id, position});
        dirty_ = true;
    }

    void clear() noexcept override {
        items_.clear();
        nodes_.clear();
        dirty_ = false;
    }

    [[nodiscard]] std::size_t size() const noexcept override { return items_.size(); }

    void rebuild() const {
        nodes_.clear();
        if (items_.empty()) {
            dirty_ = false;
            return;
        }
        geometry::BoundingBox bounds{items_[0].position, items_[0].position};
        for (std::size_t i = 1U; i < items_.size(); ++i) {
            const auto& p = items_[i].position;
            bounds.min_corner.x = std::min(bounds.min_corner.x, p.x);
            bounds.min_corner.y = std::min(bounds.min_corner.y, p.y);
            bounds.min_corner.z = std::min(bounds.min_corner.z, p.z);
            bounds.max_corner.x = std::max(bounds.max_corner.x, p.x);
            bounds.max_corner.y = std::max(bounds.max_corner.y, p.y);
            bounds.max_corner.z = std::max(bounds.max_corner.z, p.z);
        }
        bounds.max_corner.x += 1e-6;
        bounds.max_corner.y += 1e-6;
        bounds.max_corner.z += 1e-6;

        nodes_.push_back(Node{bounds});
        for (std::size_t i = 0U; i < items_.size(); ++i) {
            insert_into_node(0U, i, 0U);
        }
        dirty_ = false;
    }

    [[nodiscard]] std::vector<ItemId> find_nearest(const geometry::Point3D& target,
                                                   std::size_t k) const override {
        if (k == 0U || items_.empty()) {
            return {};
        }
        ensure_built();
        struct NodeCand {
            double dist_sq{0.0};
            std::size_t node_idx{0U};
            bool operator>(const NodeCand& o) const noexcept { return dist_sq > o.dist_sq; }
        };
        std::priority_queue<NodeCand, std::vector<NodeCand>, std::greater<NodeCand>> pq;
        pq.push(NodeCand{box_min_distance_squared(nodes_[0].bounds, target), 0U});

        std::priority_queue<detail::NeighborCandidate<ItemId>,
                            std::vector<detail::NeighborCandidate<ItemId>>,
                            detail::CandidateWorseComparator<ItemId>>
            best;

        while (!pq.empty()) {
            const NodeCand cur = pq.top();
            pq.pop();
            if (best.size() >= k && cur.dist_sq > best.top().dist_sq) {
                break;
            }
            const Node& node = nodes_[cur.node_idx];
            if (!node.is_split) {
                for (const std::size_t idx : node.item_indices) {
                    detail::push_knn_candidate(
                        best, k, items_[idx].id, distance_squared(items_[idx].position, target));
                }
            } else {
                for (std::size_t c = 0U; c < 8U; ++c) {
                    const std::size_t ch = node.children[c];
                    const double d_sq = box_min_distance_squared(nodes_[ch].bounds, target);
                    if (best.size() < k || d_sq <= best.top().dist_sq) {
                        pq.push(NodeCand{d_sq, ch});
                    }
                }
            }
        }
        return detail::finalize_knn_heap(best);
    }

    [[nodiscard]] std::vector<ItemId> query_region(
        const geometry::BoundingBox& region) const override {
        std::vector<ItemId> out;
        if (items_.empty()) {
            return out;
        }
        ensure_built();
        query_region_node(0U, region, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    [[nodiscard]] std::vector<ItemId> query_radius(const geometry::Point3D& center,
                                                   double radius_m) const {
        std::vector<ItemId> out;
        if (radius_m < 0.0 || items_.empty()) {
            return out;
        }
        ensure_built();
        query_radius_node(0U, center, radius_m * radius_m, out);
        std::sort(out.begin(), out.end());
        return out;
    }

private:
    struct Node {
        geometry::BoundingBox bounds{};
        std::array<std::size_t, 8U> children{0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};
        std::vector<std::size_t> item_indices{};
        bool is_split{false};
    };

    [[nodiscard]] std::size_t child_octant(const geometry::BoundingBox& b,
                                           const geometry::Point3D& p) const noexcept {
        const double mx = 0.5 * (b.min_corner.x + b.max_corner.x);
        const double my = 0.5 * (b.min_corner.y + b.max_corner.y);
        const double mz = 0.5 * (b.min_corner.z + b.max_corner.z);
        const std::size_t ox = (p.x >= mx) ? 1U : 0U;
        const std::size_t oy = (p.y >= my) ? 2U : 0U;
        const std::size_t oz = (p.z >= mz) ? 4U : 0U;
        return ox | oy | oz;
    }

    void split_node(std::size_t node_idx) const {
        const geometry::BoundingBox b = nodes_[node_idx].bounds;
        const double mx = 0.5 * (b.min_corner.x + b.max_corner.x);
        const double my = 0.5 * (b.min_corner.y + b.max_corner.y);
        const double mz = 0.5 * (b.min_corner.z + b.max_corner.z);

        for (std::size_t c = 0U; c < 8U; ++c) {
            const geometry::Point3D cmin{
                (c & 1U) ? mx : b.min_corner.x,
                (c & 2U) ? my : b.min_corner.y,
                (c & 4U) ? mz : b.min_corner.z};
            const geometry::Point3D cmax{
                (c & 1U) ? b.max_corner.x : mx,
                (c & 2U) ? b.max_corner.y : my,
                (c & 4U) ? b.max_corner.z : mz};
            const std::size_t child_idx = nodes_.size();
            nodes_[node_idx].children[c] = child_idx;
            nodes_.push_back(Node{geometry::BoundingBox{cmin, cmax}});
        }
        nodes_[node_idx].is_split = true;

        std::vector<std::size_t> existing = std::move(nodes_[node_idx].item_indices);
        nodes_[node_idx].item_indices.clear();
        for (const std::size_t idx : existing) {
            const std::size_t o = child_octant(b, items_[idx].position);
            nodes_[nodes_[node_idx].children[o]].item_indices.push_back(idx);
        }
    }

    void insert_into_node(std::size_t node_idx, std::size_t item_idx, std::size_t depth) const {
        if (!nodes_[node_idx].is_split) {
            if (nodes_[node_idx].item_indices.size() < kLeafCapacity || depth >= kMaxDepth) {
                nodes_[node_idx].item_indices.push_back(item_idx);
                return;
            }
            split_node(node_idx);
        }
        const std::size_t o = child_octant(nodes_[node_idx].bounds, items_[item_idx].position);
        insert_into_node(nodes_[node_idx].children[o], item_idx, depth + 1U);
    }

    void query_region_node(std::size_t node_idx,
                           const geometry::BoundingBox& region,
                           std::vector<ItemId>& out) const {
        const Node& node = nodes_[node_idx];
        if (!boxes_intersect(node.bounds, region)) {
            return;
        }
        if (!node.is_split) {
            for (const std::size_t idx : node.item_indices) {
                if (region.contains(items_[idx].position)) {
                    out.push_back(items_[idx].id);
                }
            }
            return;
        }
        for (std::size_t c = 0U; c < 8U; ++c) {
            query_region_node(node.children[c], region, out);
        }
    }

    void query_radius_node(std::size_t node_idx,
                           const geometry::Point3D& center,
                           double r_sq,
                           std::vector<ItemId>& out) const {
        const Node& node = nodes_[node_idx];
        if (box_min_distance_squared(node.bounds, center) > r_sq) {
            return;
        }
        if (!node.is_split) {
            for (const std::size_t idx : node.item_indices) {
                if (distance_squared(items_[idx].position, center) <= r_sq) {
                    out.push_back(items_[idx].id);
                }
            }
            return;
        }
        for (std::size_t c = 0U; c < 8U; ++c) {
            query_radius_node(node.children[c], center, r_sq, out);
        }
    }

    void ensure_built() const {
        std::lock_guard<std::mutex> lock(build_mutex_);
        if (dirty_) {
            rebuild();
        }
    }

    mutable std::mutex build_mutex_{};
    std::vector<detail::SpatialEntry<ItemId>> items_{};
    mutable std::vector<Node> nodes_{};
    mutable bool dirty_{false};
};

/**
 * @brief Self-selecting spatial index wrapping Grid, KDTree, QuadTree, and Octree.
 */
template <typename ItemId = std::uint64_t>
class AdaptiveSpatialIndex final : public SpatialIndex<ItemId> {
public:
    explicit AdaptiveSpatialIndex(SpatialWorkloadHint hint = SpatialWorkloadHint::Balanced,
                                  double grid_cell_size_m = 4.0) noexcept
        : hint_(hint), cell_size_m_(grid_cell_size_m) {}

    void insert(ItemId id, const geometry::Point3D& position) override {
        items_.push_back(detail::SpatialEntry<ItemId>{id, position});
        points_.push_back(position);
        dirty_ = true;
    }

    void clear() noexcept override {
        items_.clear();
        points_.clear();
        volume_ = BoundingVolume{};
        backend_.reset();
        dirty_ = false;
    }

    [[nodiscard]] std::size_t size() const noexcept override { return items_.size(); }

    void ensure_built() const {
        std::lock_guard<std::mutex> lock(build_mutex_);
        if (!dirty_ && backend_ != nullptr) {
            return;
        }
        volume_ = BoundingVolume::from_points(points_);
        const SpatialDatasetProfile profile{items_.size(), volume_, hint_, cell_size_m_};
        decision_ = SpatialIndexSelector::select(profile);

        switch (decision_.kind) {
            case SpatialIndexKind::Grid:
                backend_ = std::make_unique<ConcreteGridIndex<ItemId>>(cell_size_m_);
                break;
            case SpatialIndexKind::KDTree:
                backend_ = std::make_unique<ConcreteKDTree<ItemId>>();
                break;
            case SpatialIndexKind::QuadTree:
                backend_ = std::make_unique<ConcreteQuadTree<ItemId>>();
                break;
            case SpatialIndexKind::Octree:
                backend_ = std::make_unique<ConcreteOctree<ItemId>>();
                break;
        }
        for (const auto& e : items_) {
            backend_->insert(e.id, e.position);
        }
        sorted_id_lookup_.clear();
        sorted_id_lookup_.reserve(items_.size());
        for (std::size_t i = 0U; i < items_.size(); ++i) {
            sorted_id_lookup_.emplace_back(items_[i].id, i);
        }
        std::sort(sorted_id_lookup_.begin(), sorted_id_lookup_.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        dirty_ = false;
    }

    [[nodiscard]] std::vector<ItemId> find_nearest(const geometry::Point3D& target,
                                                   std::size_t k) const override {
        if (items_.empty() || k == 0U) {
            return {};
        }
        ensure_built();
        return backend_->find_nearest(target, k);
    }

    [[nodiscard]] std::vector<ItemId> query_region(
        const geometry::BoundingBox& region) const override {
        if (items_.empty()) {
            return {};
        }
        ensure_built();
        return backend_->query_region(region);
    }

    [[nodiscard]] std::vector<ItemId> query_radius(const geometry::Point3D& center,
                                                   double radius_m) const {
        if (items_.empty() || radius_m < 0.0) {
            return {};
        }
        ensure_built();
        const geometry::BoundingBox box{
            geometry::Point3D{center.x - radius_m, center.y - radius_m, center.z - radius_m},
            geometry::Point3D{center.x + radius_m, center.y + radius_m, center.z + radius_m}};
        const std::vector<ItemId> cand = backend_->query_region(box);
        const double r_sq = radius_m * radius_m;
        std::vector<ItemId> out;
        out.reserve(cand.size());
        // Check exact Euclidean radius via item lookup map? Or filter quickly if positions stored:
        // Rebuild fast id->pos lookup on demand or scan small candidate list cleanly:
        for (const auto& id : cand) {
            const auto pos = position_of(id);
            if (pos.has_value() && distance_squared(*pos, center) <= r_sq) {
                out.push_back(id);
            }
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    [[nodiscard]] std::optional<geometry::Point3D> position_of(ItemId id) const {
        ensure_built();
        const auto it = std::lower_bound(
            sorted_id_lookup_.begin(), sorted_id_lookup_.end(), id,
            [](const auto& pair, const ItemId& key) { return pair.first < key; });
        if (it != sorted_id_lookup_.end() && it->first == id) {
            return items_[it->second].position;
        }
        return std::nullopt;
    }

    [[nodiscard]] SpatialIndexKind selected_kind() const {
        ensure_built();
        return decision_.kind;
    }

    [[nodiscard]] const std::string& selection_rationale() const {
        ensure_built();
        return decision_.rationale;
    }

    [[nodiscard]] const BoundingVolume& bounding_volume() const {
        ensure_built();
        return volume_;
    }

private:
    mutable std::mutex build_mutex_{};
    SpatialWorkloadHint hint_{SpatialWorkloadHint::Balanced};
    double cell_size_m_{4.0};
    std::vector<detail::SpatialEntry<ItemId>> items_{};
    std::vector<geometry::Point3D> points_{};
    mutable std::vector<std::pair<ItemId, std::size_t>> sorted_id_lookup_{};
    mutable BoundingVolume volume_{};
    mutable SpatialSelectionDecision decision_{};
    mutable std::unique_ptr<SpatialIndex<ItemId>> backend_{};
    mutable bool dirty_{true};
};

struct SpatialCacheStatistics {
    std::size_t current_entries{0U};
    std::size_t capacity{0U};
    std::uint64_t hits{0U};
    std::uint64_t misses{0U};
    std::uint64_t evictions{0U};
    std::uint64_t invalidations{0U};
};

/**
 * @brief Thread-safe version-aware bounded LRU cache for spatial query results.
 */
template <typename Key, typename Value, typename Hash = std::hash<Key>>
class SpatialCache final {
public:
    explicit SpatialCache(std::size_t capacity = 256U)
        : capacity_(capacity) {
        stats_.capacity = capacity_;
    }

    void sync_version(std::uint64_t bsm_version, std::uint64_t map_revision) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (has_version_ && (bsm_version_ != bsm_version || map_revision_ != map_revision)) {
            lru_.clear();
            map_.clear();
            stats_.current_entries = 0U;
            ++stats_.invalidations;
        }
        bsm_version_ = bsm_version;
        map_revision_ = map_revision;
        has_version_ = true;
    }

    [[nodiscard]] std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = map_.find(key);
        if (it == map_.end()) {
            ++stats_.misses;
            return std::nullopt;
        }
        lru_.splice(lru_.begin(), lru_, it->second);
        ++stats_.hits;
        return detail::clone_cache_value(it->second->second);
    }

    void put(const Key& key, Value value) {
        if (capacity_ == 0U) {
            return;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = map_.find(key);
        if (it != map_.end()) {
            it->second->second = std::move(value);
            lru_.splice(lru_.begin(), lru_, it->second);
            return;
        }
        if (lru_.size() >= capacity_) {
            const auto& back = lru_.back();
            map_.erase(back.first);
            lru_.pop_back();
            ++stats_.evictions;
        }
        lru_.emplace_front(key, std::move(value));
        map_[lru_.front().first] = lru_.begin();
        stats_.current_entries = lru_.size();
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        lru_.clear();
        map_.clear();
        stats_.current_entries = 0U;
        ++stats_.invalidations;
    }

    [[nodiscard]] SpatialCacheStatistics statistics() const noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        return stats_;
    }

private:
    using ListType = std::list<std::pair<Key, Value>>;
    const std::size_t capacity_;
    mutable std::mutex mutex_{};
    ListType lru_{};
    std::unordered_map<Key, typename ListType::iterator, Hash> map_{};
    std::uint64_t bsm_version_{0U};
    std::uint64_t map_revision_{0U};
    bool has_version_{false};
    SpatialCacheStatistics stats_{};
};

} // namespace firevision::spatial

#endif // FIREVISION_SPATIAL_SPATIAL_ACCELERATION_HPP
