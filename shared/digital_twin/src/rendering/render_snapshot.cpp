#include "firevision/digital_twin/rendering/render_snapshot.hpp"

namespace firevision::digital_twin {

namespace {

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& x : src) {
        dst.push_back(x);
    }
}

} // namespace

RenderMeshBatch::RenderMeshBatch(const RenderMeshBatch& other)
    : node_id(other.node_id),
      entity(other.entity),
      layer(other.layer),
      floor_id(other.floor_id),
      selected(other.selected),
      epistemic(other.epistemic),
      world_bounds(other.world_bounds),
      mesh(other.mesh) {}

RenderMeshBatch& RenderMeshBatch::operator=(const RenderMeshBatch& other) {
    if (this == &other) {
        return *this;
    }
    node_id = other.node_id;
    entity = other.entity;
    layer = other.layer;
    floor_id = other.floor_id;
    selected = other.selected;
    epistemic = other.epistemic;
    world_bounds = other.world_bounds;
    mesh = other.mesh;
    return *this;
}

bool RenderMeshBatch::operator==(const RenderMeshBatch& other) const noexcept {
    return node_id == other.node_id && entity == other.entity && layer == other.layer &&
           floor_id == other.floor_id && selected == other.selected &&
           epistemic == other.epistemic && mesh == other.mesh;
}

bool RenderFrameStats::operator==(const RenderFrameStats& other) const noexcept {
    return visible_nodes == other.visible_nodes && culled_nodes == other.culled_nodes &&
           total_vertices == other.total_vertices && total_triangles == other.total_triangles &&
           total_lines == other.total_lines && frame_build_ns == other.frame_build_ns;
}

RenderSnapshot::RenderSnapshot(const RenderSnapshot& other)
    : frame_sequence(other.frame_sequence),
      building_id(other.building_id),
      bsm_version(other.bsm_version),
      map_revision(other.map_revision),
      generated_at(other.generated_at),
      camera(other.camera),
      matrices(other.matrices),
      active_layer_mask(other.active_layer_mask),
      active_floor_filter(other.active_floor_filter),
      selected_node_id(other.selected_node_id),
      degraded(other.degraded),
      degraded_reason(other.degraded_reason),
      stats(other.stats) {
    copy_vec(meshes, other.meshes);
    copy_vec(lines, other.lines);
    copy_vec(labels, other.labels);
}

RenderSnapshot& RenderSnapshot::operator=(const RenderSnapshot& other) {
    if (this == &other) {
        return *this;
    }
    frame_sequence = other.frame_sequence;
    building_id = other.building_id;
    bsm_version = other.bsm_version;
    map_revision = other.map_revision;
    generated_at = other.generated_at;
    camera = other.camera;
    matrices = other.matrices;
    active_layer_mask = other.active_layer_mask;
    active_floor_filter = other.active_floor_filter;
    selected_node_id = other.selected_node_id;
    degraded = other.degraded;
    degraded_reason = other.degraded_reason;
    copy_vec(meshes, other.meshes);
    copy_vec(lines, other.lines);
    copy_vec(labels, other.labels);
    stats = other.stats;
    return *this;
}

bool RenderSnapshot::operator==(const RenderSnapshot& other) const noexcept {
    return frame_sequence == other.frame_sequence && building_id == other.building_id &&
           bsm_version == other.bsm_version && map_revision == other.map_revision &&
           generated_at == other.generated_at && camera == other.camera &&
           active_layer_mask == other.active_layer_mask &&
           active_floor_filter == other.active_floor_filter &&
           selected_node_id == other.selected_node_id && degraded == other.degraded &&
           degraded_reason == other.degraded_reason && meshes == other.meshes &&
           lines == other.lines && labels == other.labels && stats == other.stats;
}

} // namespace firevision::digital_twin
