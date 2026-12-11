#include "firevision/digital_twin/scene/layer_manager.hpp"

#include <algorithm>

namespace firevision::digital_twin {

void LayerManager::set_layer_visible(TwinLayer layer, bool visible) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::uint32_t bit = layer_bit(layer);
    if (visible) {
        state_.visible_mask |= bit;
    } else {
        state_.visible_mask &= ~bit;
    }
}

void LayerManager::set_visible_mask(std::uint32_t mask) {
    std::lock_guard<std::mutex> lock(mutex_);
    state_.visible_mask = mask;
}

bool LayerManager::is_layer_visible(TwinLayer layer) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return (state_.visible_mask & layer_bit(layer)) != 0U;
}

bool LayerManager::is_mask_visible(std::uint32_t layer_mask) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return (state_.visible_mask & layer_mask) != 0U;
}

void LayerManager::set_layer_opacity(TwinLayer layer, float alpha) {
    std::lock_guard<std::mutex> lock(mutex_);
    const float clamped = std::clamp(alpha, 0.0f, 1.0f);
    // Translucent safety cap on hazard/smoke overlays so geometry & exits stay visible.
    const float safe_alpha =
        (layer == TwinLayer::FireSmoke || layer == TwinLayer::Hazards)
            ? std::min(clamped, 0.45f)
            : clamped;
    state_.opacity_overrides[layer_bit(layer)] = safe_alpha;
}

float LayerManager::layer_opacity(TwinLayer layer) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = state_.opacity_overrides.find(layer_bit(layer));
    if (it != state_.opacity_overrides.end()) {
        return it->second;
    }
    if (layer == TwinLayer::FireSmoke) {
        return 0.40f;
    }
    if (layer == TwinLayer::Hazards) {
        return 0.30f;
    }
    return 1.0f;
}

void LayerManager::set_floor_filter(std::optional<std::uint64_t> floor_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    state_.active_floor_filter = floor_id;
}

std::optional<std::uint64_t> LayerManager::floor_filter() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_.active_floor_filter;
}

bool LayerManager::passes_floor_filter(std::uint64_t floor_id) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!state_.active_floor_filter.has_value() || floor_id == 0U) {
        return true;
    }
    return *state_.active_floor_filter == floor_id;
}

ColorRgba LayerManager::apply_epistemic_override(
    ColorRgba base_color,
    EpistemicVisualStatus epistemic) noexcept {
    switch (epistemic) {
        case EpistemicVisualStatus::Unknown:
        case EpistemicVisualStatus::Stale:
            return ColorRgba{palette::kUnknownStale.r, palette::kUnknownStale.g,
                             palette::kUnknownStale.b, base_color.a};
        case EpistemicVisualStatus::Conflicting:
            return ColorRgba{palette::kWarning.r, palette::kWarning.g, palette::kWarning.b,
                             base_color.a};
        case EpistemicVisualStatus::Invalid:
            return ColorRgba{palette::kDanger.r, palette::kDanger.g, palette::kDanger.b,
                             base_color.a};
        case EpistemicVisualStatus::Known:
        case EpistemicVisualStatus::Inferred:
        case EpistemicVisualStatus::Simulated:
            return base_color;
    }
    return base_color;
}

LayerVisibilityState LayerManager::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

} // namespace firevision::digital_twin
