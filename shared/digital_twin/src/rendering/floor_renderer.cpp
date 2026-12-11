#include "firevision/digital_twin/rendering/floor_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "firevision/digital_twin/rendering/mesh_builder.hpp"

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

ColorRgba overlay_color(FloorZoneOverlayKind kind,
                        double intensity,
                        EpistemicVisualStatus epistemic) noexcept {
    const float clamped = static_cast<float>(std::clamp(intensity, 0.15, 1.0));
    // Translucent safety cap <= 0.45 so floor geometry & routes remain legible.
    const float alpha = std::min(0.45f, 0.16f + 0.28f * clamped);
    ColorRgba base;
    switch (kind) {
        case FloorZoneOverlayKind::SafeZone:
            base = ColorRgba{palette::kSuccess.r, palette::kSuccess.g, palette::kSuccess.b, alpha};
            break;
        case FloorZoneOverlayKind::FireZone:
            base = ColorRgba{palette::kDanger.r, palette::kDanger.g, palette::kDanger.b, alpha};
            break;
        case FloorZoneOverlayKind::SmokeZone:
            base = ColorRgba{0.58f, 0.64f, 0.72f, alpha};
            break;
        case FloorZoneOverlayKind::HazardZone:
            base = ColorRgba{palette::kWarning.r, palette::kWarning.g, palette::kWarning.b, alpha};
            break;
        case FloorZoneOverlayKind::StructuralDamage:
            base = ColorRgba{0.78f, 0.15f, 0.15f, alpha};
            break;
    }
    return LayerManager::apply_epistemic_override(base, epistemic);
}

ColorRgba door_color(DoorVisualState st, float floor_alpha) noexcept {
    ColorRgba c = palette::kUnknownStale;
    switch (st) {
        case DoorVisualState::Open: c = palette::kSuccess; break;
        case DoorVisualState::Closed: c = palette::kWarning; break;
        case DoorVisualState::Locked: c = palette::kPrimary; break;
        case DoorVisualState::Blocked:
        case DoorVisualState::Breached: c = palette::kDanger; break;
        case DoorVisualState::Unknown: c = palette::kUnknownStale; break;
    }
    c.a *= floor_alpha;
    return c;
}

ColorRgba window_color(WindowVisualState st, float floor_alpha) noexcept {
    ColorRgba c = palette::kUnknownStale;
    switch (st) {
        case WindowVisualState::Intact: c = ColorRgba{0.35f, 0.72f, 0.92f, 0.65f}; break;
        case WindowVisualState::Open: c = palette::kSuccess; break;
        case WindowVisualState::BrokenVenting: c = palette::kWarning; break;
        case WindowVisualState::Blocked: c = palette::kDanger; break;
        case WindowVisualState::Unknown: c = palette::kUnknownStale; break;
    }
    c.a *= floor_alpha;
    return c;
}

bool point_in_polygon(const std::vector<geometry::Point2D>& poly, double x, double y) noexcept {
    if (poly.size() < 3U) {
        return false;
    }
    bool inside = false;
    for (std::size_t i = 0U, j = poly.size() - 1U; i < poly.size(); j = i++) {
        const double xi = poly[i].x;
        const double yi = poly[i].y;
        const double xj = poly[j].x;
        const double yj = poly[j].y;
        const bool intersect =
            ((yi > y) != (yj > y)) && (x < (xj - xi) * (y - yi) / ((yj - yi) + 1e-12) + xi);
        if (intersect) {
            inside = !inside;
        }
    }
    return inside;
}

} // namespace

FloorZoneOverlaySpec::FloorZoneOverlaySpec(const FloorZoneOverlaySpec& other)
    : zone_or_room_id(other.zone_or_room_id),
      kind(other.kind),
      intensity(other.intensity),
      epistemic(other.epistemic),
      label(other.label) {
    copy_vec(boundary, other.boundary);
}

FloorZoneOverlaySpec& FloorZoneOverlaySpec::operator=(const FloorZoneOverlaySpec& other) {
    if (this == &other) {
        return *this;
    }
    zone_or_room_id = other.zone_or_room_id;
    copy_vec(boundary, other.boundary);
    kind = other.kind;
    intensity = other.intensity;
    epistemic = other.epistemic;
    label = other.label;
    return *this;
}

FloorTacticalFrame::FloorTacticalFrame(const FloorTacticalFrame& other)
    : floor_id(other.floor_id),
      elevation_m(other.elevation_m),
      visible(other.visible),
      floor_alpha(other.floor_alpha) {
    copy_vec(grid_lines, other.grid_lines);
    copy_vec(nav_graph_lines, other.nav_graph_lines);
    copy_vec(stair_connector_lines, other.stair_connector_lines);
    copy_vec(zone_overlay_meshes, other.zone_overlay_meshes);
    copy_vec(door_meshes, other.door_meshes);
    copy_vec(window_meshes, other.window_meshes);
    copy_vec(damage_meshes, other.damage_meshes);
    copy_vec(labels, other.labels);
}

FloorTacticalFrame& FloorTacticalFrame::operator=(const FloorTacticalFrame& other) {
    if (this == &other) {
        return *this;
    }
    floor_id = other.floor_id;
    elevation_m = other.elevation_m;
    visible = other.visible;
    floor_alpha = other.floor_alpha;
    copy_vec(grid_lines, other.grid_lines);
    copy_vec(nav_graph_lines, other.nav_graph_lines);
    copy_vec(stair_connector_lines, other.stair_connector_lines);
    copy_vec(zone_overlay_meshes, other.zone_overlay_meshes);
    copy_vec(door_meshes, other.door_meshes);
    copy_vec(window_meshes, other.window_meshes);
    copy_vec(damage_meshes, other.damage_meshes);
    copy_vec(labels, other.labels);
    return *this;
}

void FloorRenderer::configure_floor(const BuildingFloorSpec& floor,
                                    std::vector<BuildingRoomSpec> rooms) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& entry = floors_[floor.floor_id];
    entry.spec = floor;
    entry.rooms = std::move(rooms);
}

void FloorRenderer::set_floor_visible(std::uint64_t floor_id, bool visible) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = floors_.find(floor_id); it != floors_.end()) {
        it->second.visible = visible;
    }
}

void FloorRenderer::set_floor_filter(std::optional<std::uint64_t> active_floor_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    floor_filter_ = active_floor_id;
}

void FloorRenderer::set_floor_alpha(std::uint64_t floor_id, float alpha) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = floors_.find(floor_id); it != floors_.end()) {
        it->second.alpha = std::clamp(alpha, 0.05f, 1.0f);
    }
}

void FloorRenderer::set_grid_spacing(double spacing_m) {
    std::lock_guard<std::mutex> lock(mutex_);
    grid_spacing_m_ = std::clamp(spacing_m, 0.5, 25.0);
}

void FloorRenderer::set_nav_edges(std::uint64_t floor_id,
                                  std::vector<FloorNavEdgeSpec> edges) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = floors_.find(floor_id); it != floors_.end()) {
        it->second.nav_edges = std::move(edges);
    }
}

void FloorRenderer::set_zone_overlays(std::uint64_t floor_id,
                                      std::vector<FloorZoneOverlaySpec> overlays) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = floors_.find(floor_id); it != floors_.end()) {
        it->second.overlays = std::move(overlays);
    }
}

void FloorRenderer::set_door_state(std::uint64_t floor_id, const FloorPortalState& door) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = floors_.find(floor_id); it != floors_.end()) {
        it->second.doors[door.id] = door;
    }
}

void FloorRenderer::set_window_state(std::uint64_t floor_id, const FloorPortalState& window) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = floors_.find(floor_id); it != floors_.end()) {
        it->second.windows[window.id] = window;
    }
}

FloorTacticalFrame FloorRenderer::assemble_locked(const FloorEntry& f) const {
    FloorTacticalFrame out;
    out.floor_id = f.spec.floor_id;
    out.elevation_m = f.spec.elevation_m;
    const bool passes_filter =
        !floor_filter_.has_value() || *floor_filter_ == f.spec.floor_id;
    out.visible = f.visible && passes_filter;
    out.floor_alpha = f.alpha;
    if (!out.visible) {
        return out;
    }

    // 1. Tactical Metric Snap Grid
    double x0 = 0.0;
    double y0 = 0.0;
    double x1 = 20.0;
    double y1 = 20.0;
    if (!f.spec.footprint.empty()) {
        x0 = x1 = f.spec.footprint.front().x;
        y0 = y1 = f.spec.footprint.front().y;
        for (const auto& p : f.spec.footprint) {
            x0 = std::min(x0, p.x);
            y0 = std::min(y0, p.y);
            x1 = std::max(x1, p.x);
            y1 = std::max(y1, p.y);
        }
    }
    const double gz = f.spec.elevation_m + 0.03;
    const ColorRgba grid_c{0.22f, 0.27f, 0.34f, 0.35f * f.alpha};
    for (double x = x0; x <= x1 + 1e-6; x += grid_spacing_m_) {
        out.grid_lines.push_back(
            {{x, y0, gz}, {x, y1, gz}, grid_c, f.spec.floor_id, layer_bit(TwinLayer::Grid)});
    }
    for (double y = y0; y <= y1 + 1e-6; y += grid_spacing_m_) {
        out.grid_lines.push_back(
            {{x0, y, gz}, {x1, y, gz}, grid_c, f.spec.floor_id, layer_bit(TwinLayer::Grid)});
    }

    // 2. Navigation Graph & Stair Connectivity
    const double nz = f.spec.elevation_m + 0.14;
    for (const auto& e : f.nav_edges) {
        if (e.stair_connection) {
            ColorRgba sc = e.blocked ? palette::kDanger : palette::kPrimary;
            sc.a *= f.alpha;
            out.stair_connector_lines.push_back(
                {{e.from.x, e.from.y, nz}, {e.to.x, e.to.y, nz + f.spec.floor_height_m}, sc,
                 e.edge_id, layer_bit(TwinLayer::Stairs)});
        } else {
            ColorRgba nc = e.blocked ? palette::kDanger : ColorRgba{0.40f, 0.78f, 0.96f, 0.85f};
            nc.a *= f.alpha;
            out.nav_graph_lines.push_back(
                {{e.from.x, e.from.y, nz}, {e.to.x, e.to.y, nz}, nc, e.edge_id,
                 layer_bit(TwinLayer::EscapeRoutes)});
        }
    }

    // 3. Fire, Smoke, Safe, Hazard & Structural Damage Overlays (Translucent capped alpha)
    for (const auto& ov : f.overlays) {
        ColorRgba c = overlay_color(ov.kind, ov.intensity, ov.epistemic);
        c.a *= f.alpha;
        if (ov.kind == FloorZoneOverlayKind::StructuralDamage) {
            out.damage_meshes.push_back(
                MeshBuilder::build_room_floor(
                    ov.boundary, f.spec.elevation_m + 0.08, c, ov.zone_or_room_id));
        } else {
            out.zone_overlay_meshes.push_back(
                MeshBuilder::build_room_floor(
                    ov.boundary, f.spec.elevation_m + 0.06, c, ov.zone_or_room_id));
        }
    }

    // 4. Dynamic Door & Window States
    for (const auto& [did, d] : f.doors) {
        out.door_meshes.push_back(
            MeshBuilder::build_door_portal(
                d.position, f.spec.elevation_m, d.width_m, 2.2,
                door_color(d.door_state, f.alpha), did));
    }
    for (const auto& [wid, w] : f.windows) {
        out.window_meshes.push_back(
            MeshBuilder::build_window_opening(
                w.position, f.spec.elevation_m, 1.0, w.width_m, 1.3,
                window_color(w.window_state, f.alpha), wid));
    }

    // 5. Room Labels (with epistemic coloring)
    for (const auto& r : f.rooms) {
        double cx = 0.0;
        double cy = 0.0;
        if (!r.boundary.empty()) {
            for (const auto& p : r.boundary) {
                cx += p.x;
                cy += p.y;
            }
            cx /= static_cast<double>(r.boundary.size());
            cy /= static_cast<double>(r.boundary.size());
        }
        TwinLabelItem lbl;
        lbl.node_id = r.room_id;
        lbl.floor_id = f.spec.floor_id;
        lbl.world_position = {cx, cy, f.spec.elevation_m + 0.4};
        lbl.text = r.label;
        lbl.epistemic = r.epistemic;
        lbl.color = LayerManager::apply_epistemic_override(palette::kText, r.epistemic);
        out.labels.push_back(std::move(lbl));
    }

    return out;
}

std::optional<FloorTacticalFrame> FloorRenderer::build_floor_frame(
    std::uint64_t floor_id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = floors_.find(floor_id);
    if (it == floors_.end()) {
        return std::nullopt;
    }
    return assemble_locked(it->second);
}

std::vector<FloorTacticalFrame> FloorRenderer::build_all_visible_frames() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<FloorTacticalFrame> frames;
    frames.reserve(floors_.size());
    for (const auto& [id, f] : floors_) {
        (void)id;
        auto fr = assemble_locked(f);
        if (fr.visible) {
            frames.push_back(std::move(fr));
        }
    }
    return frames;
}

std::optional<std::uint64_t> FloorRenderer::pick_room_at(
    std::uint64_t floor_id, double x_m, double y_m) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = floors_.find(floor_id);
    if (it == floors_.end()) {
        return std::nullopt;
    }
    for (const auto& r : it->second.rooms) {
        if (point_in_polygon(r.boundary, x_m, y_m)) {
            return r.room_id;
        }
    }
    return std::nullopt;
}

} // namespace firevision::digital_twin
