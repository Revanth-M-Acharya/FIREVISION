#include "firevision/digital_twin/scene/scene_graph.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace firevision::digital_twin {

namespace {

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& item : src) {
        dst.push_back(item);
    }
}

spatial::BoundingVolume transform_aabb(const spatial::BoundingVolume& local,
                                       const Mat4x4& world) noexcept {
    if (!local.valid) {
        return spatial::BoundingVolume{};
    }
    const auto& mn = local.aabb.min_corner;
    const auto& mx = local.aabb.max_corner;
    const geometry::Point3D corners[8] = {
        {mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z},
        {mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z}, {mn.x, mx.y, mx.z}, {mx.x, mx.y, mx.z}};
    geometry::Point3D wmin = world.transform_point(corners[0]);
    geometry::Point3D wmax = wmin;
    for (int i = 1; i < 8; ++i) {
        const auto p = world.transform_point(corners[i]);
        wmin.x = std::min(wmin.x, p.x);
        wmin.y = std::min(wmin.y, p.y);
        wmin.z = std::min(wmin.z, p.z);
        wmax.x = std::max(wmax.x, p.x);
        wmax.y = std::max(wmax.y, p.y);
        wmax.z = std::max(wmax.z, p.z);
    }
    return spatial::BoundingVolume::from_box(geometry::BoundingBox{wmin, wmax});
}

} // namespace

SceneNode::SceneNode(const SceneNode& other)
    : node_id(other.node_id),
      parent_id(other.parent_id),
      entity(other.entity),
      layer(other.layer),
      floor_id(other.floor_id),
      floor_index(other.floor_index),
      is_floor_root(other.is_floor_root),
      clippable(other.clippable),
      pickable(other.pickable),
      visible(other.visible),
      selected(other.selected),
      epistemic(other.epistemic),
      label(other.label),
      local_transform(other.local_transform),
      world_transform(other.world_transform),
      local_bounds(other.local_bounds),
      world_bounds(other.world_bounds),
      mesh(other.mesh),
      dirty_flags(other.dirty_flags) {
    copy_vec(lines, other.lines);
    copy_vec(children, other.children);
}

SceneNode& SceneNode::operator=(const SceneNode& other) {
    if (this == &other) {
        return *this;
    }
    node_id = other.node_id;
    parent_id = other.parent_id;
    entity = other.entity;
    layer = other.layer;
    floor_id = other.floor_id;
    floor_index = other.floor_index;
    is_floor_root = other.is_floor_root;
    clippable = other.clippable;
    pickable = other.pickable;
    visible = other.visible;
    selected = other.selected;
    epistemic = other.epistemic;
    label = other.label;
    local_transform = other.local_transform;
    world_transform = other.world_transform;
    local_bounds = other.local_bounds;
    world_bounds = other.world_bounds;
    mesh = other.mesh;
    copy_vec(lines, other.lines);
    copy_vec(children, other.children);
    dirty_flags = other.dirty_flags;
    return *this;
}

SceneGraph::SceneGraph() { clear(); }

void SceneGraph::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    nodes_.clear();
    selected_id_.reset();
    SceneNode root;
    root.node_id = 1U;
    root.parent_id = 0U;
    root.entity = EntityRef{EntityKind::Root, 0U, 0U};
    root.layer = TwinLayer::BuildingShell;
    root.pickable = false;
    root.label = "SceneRoot";
    nodes_[1U] = std::move(root);
}

void SceneGraph::upsert_node(SceneNode node) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (node.node_id == 0U) {
        return;
    }
    if (node.node_id != 1U && node.parent_id == 0U) {
        node.parent_id = 1U;
    }
    if (node.parent_id != 0U && nodes_.count(node.parent_id) > 0U) {
        auto& ch = nodes_.at(node.parent_id).children;
        if (std::find(ch.begin(), ch.end(), node.node_id) == ch.end()) {
            ch.push_back(node.node_id);
        }
    }
    if (const auto it = nodes_.find(node.node_id); it != nodes_.end()) {
        for (std::uint64_t cid : it->second.children) {
            if (std::find(node.children.begin(), node.children.end(), cid) == node.children.end()) {
                node.children.push_back(cid);
            }
        }
    }
    node.dirty_flags = static_cast<std::uint32_t>(DirtyFlags::All);
    nodes_[node.node_id] = std::move(node);
}

bool SceneGraph::remove_node(std::uint64_t node_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (node_id <= 1U) {
        return false;
    }
    const auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return false;
    }
    const std::uint64_t pid = it->second.parent_id;
    const auto children_copy = it->second.children;
    if (pid != 0U && nodes_.count(pid) > 0U) {
        auto& ch = nodes_.at(pid).children;
        ch.erase(std::remove(ch.begin(), ch.end(), node_id), ch.end());
    }
    nodes_.erase(it);
    if (selected_id_.has_value() && *selected_id_ == node_id) {
        selected_id_.reset();
    }
    // Reparent orphaned children safely to root or remove recursively
    for (std::uint64_t cid : children_copy) {
        if (nodes_.count(cid) > 0U) {
            nodes_.at(cid).parent_id = 1U;
            nodes_.at(1U).children.push_back(cid);
        }
    }
    return true;
}

bool SceneGraph::set_local_transform(std::uint64_t node_id, const Mat4x4& transform) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return false;
    }
    it->second.local_transform = transform;
    it->second.dirty_flags |= static_cast<std::uint32_t>(DirtyFlags::Transform);
    return true;
}

bool SceneGraph::set_node_visible(std::uint64_t node_id, bool visible) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return false;
    }
    it->second.visible = visible;
    it->second.dirty_flags |= static_cast<std::uint32_t>(DirtyFlags::Visibility);
    return true;
}

bool SceneGraph::set_node_epistemic(std::uint64_t node_id, EpistemicVisualStatus epistemic) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return false;
    }
    it->second.epistemic = epistemic;
    it->second.dirty_flags |= static_cast<std::uint32_t>(DirtyFlags::Material);
    return true;
}

void SceneGraph::select_node(std::optional<std::uint64_t> node_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& [id, node] : nodes_) {
        (void)id;
        node.selected = (node_id.has_value() && node.node_id == *node_id);
    }
    selected_id_ = (node_id.has_value() && nodes_.count(*node_id) > 0U) ? node_id : std::nullopt;
}

std::optional<std::uint64_t> SceneGraph::selected_node_id() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return selected_id_;
}

void SceneGraph::set_explosion_gap_m(double gap_m) {
    std::lock_guard<std::mutex> lock(mutex_);
    explosion_gap_m_ = std::max(0.0, gap_m);
    for (auto& [id, node] : nodes_) {
        (void)id;
        if (node.is_floor_root) {
            node.dirty_flags |= static_cast<std::uint32_t>(DirtyFlags::Transform);
        }
    }
}

double SceneGraph::explosion_gap_m() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return explosion_gap_m_;
}

void SceneGraph::update_subtree_locked(std::uint64_t node_id,
                                       const Mat4x4& parent_world,
                                       bool force_dirty) {
    auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return;
    }
    auto& node = it->second;
    const bool dirty = force_dirty || (node.dirty_flags != 0U);
    if (dirty) {
        Mat4x4 local = node.local_transform;
        if (node.is_floor_root && explosion_gap_m_ > 0.0) {
            local = Mat4x4::translation(
                        0.0, 0.0, static_cast<double>(node.floor_index) * explosion_gap_m_) *
                    local;
        }
        node.world_transform = parent_world * local;
        node.world_bounds = transform_aabb(node.local_bounds, node.world_transform);
        node.dirty_flags = 0U;
    }
    const Mat4x4 my_world = node.world_transform;
    const auto ch = node.children;
    for (std::uint64_t cid : ch) {
        update_subtree_locked(cid, my_world, dirty);
    }
}

void SceneGraph::update_world_transforms() {
    std::lock_guard<std::mutex> lock(mutex_);
    update_subtree_locked(1U, Mat4x4::identity(), false);
}

std::optional<SceneNode> SceneGraph::find_node(std::uint64_t node_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = nodes_.find(node_id);
    if (it == nodes_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::vector<SceneNode> SceneGraph::all_nodes_snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<SceneNode> out;
    out.reserve(nodes_.size());
    for (const auto& [id, node] : nodes_) {
        (void)id;
        out.push_back(node);
    }
    return out;
}

spatial::BoundingVolume SceneGraph::building_bounds() const {
    std::lock_guard<std::mutex> lock(mutex_);
    spatial::BoundingVolume agg;
    for (const auto& [id, node] : nodes_) {
        if (id == 1U || !node.visible || !node.world_bounds.valid) {
            continue;
        }
        agg = agg.valid ? agg.merged(node.world_bounds) : node.world_bounds;
    }
    return agg;
}

std::size_t SceneGraph::node_count() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return nodes_.size();
}

} // namespace firevision::digital_twin
