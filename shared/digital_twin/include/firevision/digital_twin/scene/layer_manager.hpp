#ifndef FIREVISION_DIGITAL_TWIN_SCENE_LAYER_MANAGER_HPP
#define FIREVISION_DIGITAL_TWIN_SCENE_LAYER_MANAGER_HPP

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>

#include "firevision/digital_twin/digital_twin_types.hpp"

namespace firevision::digital_twin {

struct LayerVisibilityState {
    std::uint32_t visible_mask{layer_bit(TwinLayer::All)};
    std::optional<std::uint64_t> active_floor_filter{};
    std::map<std::uint32_t, float> opacity_overrides{};
};

class LayerManager final {
public:
    LayerManager() = default;
    ~LayerManager() = default;

    LayerManager(const LayerManager&) = delete;
    LayerManager& operator=(const LayerManager&) = delete;

    void set_layer_visible(TwinLayer layer, bool visible);
    void set_visible_mask(std::uint32_t mask);
    [[nodiscard]] bool is_layer_visible(TwinLayer layer) const noexcept;
    [[nodiscard]] bool is_mask_visible(std::uint32_t layer_mask) const noexcept;

    void set_layer_opacity(TwinLayer layer, float alpha);
    [[nodiscard]] float layer_opacity(TwinLayer layer) const noexcept;

    void set_floor_filter(std::optional<std::uint64_t> floor_id);
    [[nodiscard]] std::optional<std::uint64_t> floor_filter() const noexcept;
    [[nodiscard]] bool passes_floor_filter(std::uint64_t floor_id) const noexcept;

    // Enforces DOCS/09-building-state-model.md epistemic safety rule:
    // unknown, stale, conflicting, or invalid critical entities cannot render green/safe.
    [[nodiscard]] static ColorRgba apply_epistemic_override(
        ColorRgba base_color,
        EpistemicVisualStatus epistemic) noexcept;

    [[nodiscard]] LayerVisibilityState snapshot() const;

private:
    mutable std::mutex mutex_{};
    LayerVisibilityState state_{};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_SCENE_LAYER_MANAGER_HPP
