#ifndef FIREVISION_DIGITAL_TWIN_SERIALIZATION_EXPORT_MANAGER_HPP
#define FIREVISION_DIGITAL_TWIN_SERIALIZATION_EXPORT_MANAGER_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "firevision/digital_twin/dashboard/dashboard_model.hpp"
#include "firevision/digital_twin/rendering/render_snapshot.hpp"

namespace firevision::digital_twin {

struct GpuBufferBundle {
    static constexpr std::size_t kVertexFloatStride = 10U; // x,y,z, nx,ny,nz, r,g,b,a

    std::size_t vertex_count{0U};
    std::size_t index_count{0U};
    std::vector<float> vertex_floats{};
    std::vector<std::uint32_t> indices{};
    std::vector<std::uint64_t> vertex_node_ids{};

    GpuBufferBundle() = default;
    GpuBufferBundle(const GpuBufferBundle& other);
    GpuBufferBundle(GpuBufferBundle&& other) noexcept = default;
    GpuBufferBundle& operator=(const GpuBufferBundle& other);
    GpuBufferBundle& operator=(GpuBufferBundle&& other) noexcept = default;
    ~GpuBufferBundle() = default;
};

// Stateless deterministic exporters for SVG floor plans, JSON read-models, and flat GPU buffers (Phase 4.8).
class ExportManager final {
public:
    [[nodiscard]] static std::string export_svg_floor(
        const RenderSnapshot& snapshot,
        std::optional<std::uint64_t> floor_id = std::nullopt,
        std::size_t width_px = 1280U,
        std::size_t height_px = 800U);

    [[nodiscard]] static std::string export_json_frame(const RenderSnapshot& snapshot);

    [[nodiscard]] static std::string export_json_dashboard(const DashboardSnapshot& dashboard);

    [[nodiscard]] static GpuBufferBundle export_gpu_buffers(const RenderSnapshot& snapshot);
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_SERIALIZATION_EXPORT_MANAGER_HPP
