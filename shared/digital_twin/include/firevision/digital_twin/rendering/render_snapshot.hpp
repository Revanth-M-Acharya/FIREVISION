#ifndef FIREVISION_DIGITAL_TWIN_RENDERING_RENDER_SNAPSHOT_HPP
#define FIREVISION_DIGITAL_TWIN_RENDERING_RENDER_SNAPSHOT_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "firevision/digital_twin/camera/camera_controller.hpp"
#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/spatial/spatial_acceleration.hpp"
#include "firevision/time/time.hpp"

namespace firevision::digital_twin {

struct RenderMeshBatch {
    std::uint64_t node_id{0U};
    EntityRef entity{};
    TwinLayer layer{TwinLayer::Rooms};
    std::uint64_t floor_id{0U};
    bool selected{false};
    EpistemicVisualStatus epistemic{EpistemicVisualStatus::Known};
    spatial::BoundingVolume world_bounds{};
    TwinMeshData mesh{};

    RenderMeshBatch() = default;
    RenderMeshBatch(const RenderMeshBatch& other);
    RenderMeshBatch(RenderMeshBatch&& other) noexcept = default;
    RenderMeshBatch& operator=(const RenderMeshBatch& other);
    RenderMeshBatch& operator=(RenderMeshBatch&& other) noexcept = default;
    ~RenderMeshBatch() = default;

    [[nodiscard]] bool operator==(const RenderMeshBatch& other) const noexcept;
};

struct RenderFrameStats {
    std::uint64_t visible_nodes{0U};
    std::uint64_t culled_nodes{0U};
    std::uint64_t total_vertices{0U};
    std::uint64_t total_triangles{0U};
    std::uint64_t total_lines{0U};
    std::uint64_t frame_build_ns{0U};

    [[nodiscard]] bool operator==(const RenderFrameStats& other) const noexcept;
};

struct RenderSnapshot final : public serialization::Serializable {
    std::uint64_t frame_sequence{0U};
    std::uint64_t building_id{0U};
    std::uint64_t bsm_version{0U};
    std::uint64_t map_revision{0U};
    time::Timestamp generated_at{};
    CameraStateSnapshot camera{};
    CameraMatrices matrices{};
    std::uint32_t active_layer_mask{layer_bit(TwinLayer::All)};
    std::optional<std::uint64_t> active_floor_filter{};
    std::optional<std::uint64_t> selected_node_id{};
    bool degraded{false};
    std::string degraded_reason{};

    std::vector<RenderMeshBatch> meshes{};
    std::vector<TwinLineSegment> lines{};
    std::vector<TwinLabelItem> labels{};
    RenderFrameStats stats{};

    RenderSnapshot() = default;
    RenderSnapshot(const RenderSnapshot& other);
    RenderSnapshot(RenderSnapshot&& other) noexcept = default;
    RenderSnapshot& operator=(const RenderSnapshot& other);
    RenderSnapshot& operator=(RenderSnapshot&& other) noexcept = default;
    ~RenderSnapshot() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kDigitalTwinSceneVersion;
    }

    [[nodiscard]] bool operator==(const RenderSnapshot& other) const noexcept;
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_RENDERING_RENDER_SNAPSHOT_HPP
