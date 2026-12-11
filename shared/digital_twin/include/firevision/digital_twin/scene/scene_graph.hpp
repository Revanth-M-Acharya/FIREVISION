#ifndef FIREVISION_DIGITAL_TWIN_SCENE_SCENE_GRAPH_HPP
#define FIREVISION_DIGITAL_TWIN_SCENE_SCENE_GRAPH_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/spatial/spatial_acceleration.hpp"

namespace firevision::digital_twin {

enum class DirtyFlags : std::uint32_t {
    None = 0U,
    Transform = (1U << 0U),
    Geometry = (1U << 1U),
    Material = (1U << 2U),
    Visibility = (1U << 3U),
    Bounds = (1U << 4U),
    All = 0xFFFFFFFFU
};

struct SceneNode {
    std::uint64_t node_id{0U};
    std::uint64_t parent_id{0U};
    EntityRef entity{};
    TwinLayer layer{TwinLayer::Rooms};
    std::uint64_t floor_id{0U};
    std::uint32_t floor_index{0U};
    bool is_floor_root{false};
    bool clippable{true};
    bool pickable{true};
    bool visible{true};
    bool selected{false};
    EpistemicVisualStatus epistemic{EpistemicVisualStatus::Known};
    std::string label{};

    Mat4x4 local_transform{};
    Mat4x4 world_transform{};
    spatial::BoundingVolume local_bounds{};
    spatial::BoundingVolume world_bounds{};
    TwinMeshData mesh{};
    std::vector<TwinLineSegment> lines{};
    std::vector<std::uint64_t> children{};
    std::uint32_t dirty_flags{static_cast<std::uint32_t>(DirtyFlags::All)};

    SceneNode() = default;
    SceneNode(const SceneNode& other);
    SceneNode(SceneNode&& other) noexcept = default;
    SceneNode& operator=(const SceneNode& other);
    SceneNode& operator=(SceneNode&& other) noexcept = default;
    ~SceneNode() = default;
};

class SceneGraph final {
public:
    SceneGraph();
    ~SceneGraph() = default;

    SceneGraph(const SceneGraph&) = delete;
    SceneGraph& operator=(const SceneGraph&) = delete;

    void clear();
    void upsert_node(SceneNode node);
    bool remove_node(std::uint64_t node_id);
    bool set_local_transform(std::uint64_t node_id, const Mat4x4& transform);
    bool set_node_visible(std::uint64_t node_id, bool visible);
    bool set_node_epistemic(std::uint64_t node_id, EpistemicVisualStatus epistemic);

    void select_node(std::optional<std::uint64_t> node_id);
    [[nodiscard]] std::optional<std::uint64_t> selected_node_id() const noexcept;

    void set_explosion_gap_m(double gap_m);
    [[nodiscard]] double explosion_gap_m() const noexcept;

    void update_world_transforms();
    [[nodiscard]] std::optional<SceneNode> find_node(std::uint64_t node_id) const;
    [[nodiscard]] std::vector<SceneNode> all_nodes_snapshot() const;
    [[nodiscard]] spatial::BoundingVolume building_bounds() const;
    [[nodiscard]] std::size_t node_count() const noexcept;

private:
    void update_subtree_locked(std::uint64_t node_id, const Mat4x4& parent_world, bool force_dirty);

    mutable std::mutex mutex_{};
    std::map<std::uint64_t, SceneNode> nodes_{};
    std::optional<std::uint64_t> selected_id_{};
    double explosion_gap_m_{0.0};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_SCENE_SCENE_GRAPH_HPP
