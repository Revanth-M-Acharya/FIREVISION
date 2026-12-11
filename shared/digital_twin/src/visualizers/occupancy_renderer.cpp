#include "firevision/digital_twin/visualizers/occupancy_renderer.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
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

ColorRgba role_base_color(sensors::TrackedPersonRole role) noexcept {
    switch (role) {
        case sensors::TrackedPersonRole::People:
            return ColorRgba{0.25f, 0.72f, 0.96f, 0.95f};
        case sensors::TrackedPersonRole::Firefighter:
            return ColorRgba{1.00f, 0.42f, 0.12f, 0.98f};
        case sensors::TrackedPersonRole::Visitor:
            return ColorRgba{0.56f, 0.80f, 0.96f, 0.92f};
        case sensors::TrackedPersonRole::Disabled:
            return ColorRgba{0.82f, 0.40f, 0.96f, 0.98f};
        case sensors::TrackedPersonRole::Child:
            return ColorRgba{1.00f, 0.84f, 0.25f, 0.98f};
        case sensors::TrackedPersonRole::Patient:
            return ColorRgba{0.96f, 0.34f, 0.56f, 0.98f};
        case sensors::TrackedPersonRole::Security:
            return ColorRgba{0.22f, 0.48f, 0.88f, 0.96f};
        case sensors::TrackedPersonRole::Maintenance:
            return ColorRgba{0.28f, 0.78f, 0.64f, 0.95f};
    }
    return palette::kPrimary;
}

EpistemicVisualStatus map_occupant_epistemic(const sensors::TrackedEntityRecord& rec) noexcept {
    if (rec.simulated) {
        return EpistemicVisualStatus::Simulated;
    }
    if (rec.stale) {
        return EpistemicVisualStatus::Stale;
    }
    if (rec.confidence >= 0.75) {
        return EpistemicVisualStatus::Known;
    }
    return EpistemicVisualStatus::Inferred;
}

std::vector<geometry::Point2D> fallback_zone_poly(std::uint64_t room_id, double z) {
    (void)z;
    const double ox = static_cast<double>(room_id % 10U) * 5.0;
    const double oy = static_cast<double>((room_id / 10U) % 10U) * 5.0;
    return {{ox, oy}, {ox + 4.0, oy}, {ox + 4.0, oy + 4.0}, {ox, oy + 4.0}};
}

TwinMeshData build_role_glyph(OccupantGlyphShape shape,
                              const geometry::Point3D& p,
                              std::uint32_t group_count,
                              const ColorRgba& color,
                              std::uint64_t track_id) {
    const double scale = group_count > 1U
                             ? std::min(1.6, 1.0 + 0.12 * static_cast<double>(group_count - 1U))
                             : 1.0;
    switch (shape) {
        case OccupantGlyphShape::StandardCircle:
            return MeshBuilder::build_box({p.x - 0.25 * scale, p.y - 0.25 * scale, p.z},
                                          {p.x + 0.25 * scale, p.y + 0.25 * scale, p.z + 1.65},
                                          color, track_id);
        case OccupantGlyphShape::FirefighterShield:
            return MeshBuilder::build_box({p.x - 0.34 * scale, p.y - 0.34 * scale, p.z},
                                          {p.x + 0.34 * scale, p.y + 0.34 * scale, p.z + 1.85},
                                          color, track_id);
        case OccupantGlyphShape::VisitorCapsule:
            return MeshBuilder::build_box({p.x - 0.22 * scale, p.y - 0.22 * scale, p.z},
                                          {p.x + 0.22 * scale, p.y + 0.22 * scale, p.z + 1.60},
                                          color, track_id);
        case OccupantGlyphShape::DisabledWheelchair:
            return MeshBuilder::build_box({p.x - 0.42 * scale, p.y - 0.42 * scale, p.z},
                                          {p.x + 0.42 * scale, p.y + 0.42 * scale, p.z + 1.25},
                                          color, track_id);
        case OccupantGlyphShape::ChildSmallDiamond:
            return MeshBuilder::build_box({p.x - 0.18 * scale, p.y - 0.18 * scale, p.z},
                                          {p.x + 0.18 * scale, p.y + 0.18 * scale, p.z + 1.15},
                                          color, track_id);
        case OccupantGlyphShape::PatientStretcher:
            return MeshBuilder::build_box({p.x - 0.75 * scale, p.y - 0.35 * scale, p.z},
                                          {p.x + 0.75 * scale, p.y + 0.35 * scale, p.z + 0.90},
                                          color, track_id);
        case OccupantGlyphShape::SecurityBadge:
            return MeshBuilder::build_box({p.x - 0.30 * scale, p.y - 0.30 * scale, p.z},
                                          {p.x + 0.30 * scale, p.y + 0.30 * scale, p.z + 1.75},
                                          color, track_id);
        case OccupantGlyphShape::MaintenanceWrench:
            return MeshBuilder::build_box({p.x - 0.28 * scale, p.y - 0.28 * scale, p.z},
                                          {p.x + 0.28 * scale, p.y + 0.28 * scale, p.z + 1.70},
                                          color, track_id);
    }
    return MeshBuilder::build_box({p.x - 0.25, p.y - 0.25, p.z},
                                  {p.x + 0.25, p.y + 0.25, p.z + 1.65}, color, track_id);
}

TwinMeshData build_pulsing_halo(const geometry::Point3D& p,
                                float pulse,
                                std::uint64_t track_id) {
    const double radius = 0.60 + 0.30 * static_cast<double>(pulse);
    ColorRgba c = palette::kDanger;
    c.a = 0.50f + 0.35f * pulse;
    return MeshBuilder::build_box({p.x - radius, p.y - radius, p.z + 0.02},
                                  {p.x + radius, p.y + radius, p.z + 0.22}, c, track_id);
}

std::string build_occupant_label(const sensors::TrackedEntityRecord& rec,
                                 bool trapped_or_stalled) {
    std::ostringstream os;
    if (!rec.callsign_or_label.empty()) {
        os << rec.callsign_or_label;
    } else {
        os << sensors::to_string(rec.role) << "#" << rec.track_id;
    }
    if (rec.group_count > 1U) {
        os << " (x" << rec.group_count << ")";
    }
    if (trapped_or_stalled) {
        os << " [" << sensors::to_string(rec.movement_state) << "]";
    } else if (!rec.destination_label.empty()) {
        os << " -> " << rec.destination_label;
    }
    return os.str();
}

} // namespace

OccupancyRenderFrame::OccupancyRenderFrame(const OccupancyRenderFrame& other)
    : generated_at(other.generated_at),
      snapshot_sequence(other.snapshot_sequence),
      anim_phase(other.anim_phase),
      active_floor_filter(other.active_floor_filter),
      active_role_filter(other.active_role_filter),
      total_rendered_tracks(other.total_rendered_tracks),
      trapped_or_stalled_count(other.trapped_or_stalled_count),
      vulnerable_count(other.vulnerable_count),
      group_total_people(other.group_total_people),
      congested_zone_count(other.congested_zone_count) {
    copy_vec(occupants, other.occupants);
    copy_vec(congestion_zones, other.congestion_zones);
    copy_vec(glyph_meshes, other.glyph_meshes);
    copy_vec(trapped_halo_meshes, other.trapped_halo_meshes);
    copy_vec(congestion_meshes, other.congestion_meshes);
    copy_vec(historical_trail_lines, other.historical_trail_lines);
    copy_vec(predicted_path_lines, other.predicted_path_lines);
    copy_vec(destination_lines, other.destination_lines);
    copy_vec(labels, other.labels);
}

OccupancyRenderFrame& OccupancyRenderFrame::operator=(const OccupancyRenderFrame& other) {
    if (this == &other) {
        return *this;
    }
    generated_at = other.generated_at;
    snapshot_sequence = other.snapshot_sequence;
    anim_phase = other.anim_phase;
    active_floor_filter = other.active_floor_filter;
    active_role_filter = other.active_role_filter;
    total_rendered_tracks = other.total_rendered_tracks;
    trapped_or_stalled_count = other.trapped_or_stalled_count;
    vulnerable_count = other.vulnerable_count;
    group_total_people = other.group_total_people;
    congested_zone_count = other.congested_zone_count;
    copy_vec(occupants, other.occupants);
    copy_vec(congestion_zones, other.congestion_zones);
    copy_vec(glyph_meshes, other.glyph_meshes);
    copy_vec(trapped_halo_meshes, other.trapped_halo_meshes);
    copy_vec(congestion_meshes, other.congestion_meshes);
    copy_vec(historical_trail_lines, other.historical_trail_lines);
    copy_vec(predicted_path_lines, other.predicted_path_lines);
    copy_vec(destination_lines, other.destination_lines);
    copy_vec(labels, other.labels);
    return *this;
}

OccupancyRenderer::OccupancyRenderer(std::string renderer_id)
    : id_(renderer_id.empty() ? "dt-occupancy-renderer" : std::move(renderer_id)) {}

void OccupancyRenderer::set_room_geometry(OccupantZoneGeometry geom) {
    std::lock_guard<std::mutex> lock(mutex_);
    room_geom_[geom.room_id] = std::move(geom);
}

void OccupancyRenderer::set_floor_filter(std::optional<std::uint64_t> floor_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    floor_filter_ = floor_id;
}

void OccupancyRenderer::set_role_filter(std::optional<sensors::TrackedPersonRole> role) {
    std::lock_guard<std::mutex> lock(mutex_);
    role_filter_ = role;
}

void OccupancyRenderer::set_congestion_threshold(std::uint32_t headcount_threshold) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    congestion_threshold_ = std::max(1U, headcount_threshold);
}

OccupantGlyphShape OccupancyRenderer::shape_for(sensors::TrackedPersonRole role) noexcept {
    switch (role) {
        case sensors::TrackedPersonRole::People: return OccupantGlyphShape::StandardCircle;
        case sensors::TrackedPersonRole::Firefighter: return OccupantGlyphShape::FirefighterShield;
        case sensors::TrackedPersonRole::Visitor: return OccupantGlyphShape::VisitorCapsule;
        case sensors::TrackedPersonRole::Disabled: return OccupantGlyphShape::DisabledWheelchair;
        case sensors::TrackedPersonRole::Child: return OccupantGlyphShape::ChildSmallDiamond;
        case sensors::TrackedPersonRole::Patient: return OccupantGlyphShape::PatientStretcher;
        case sensors::TrackedPersonRole::Security: return OccupantGlyphShape::SecurityBadge;
        case sensors::TrackedPersonRole::Maintenance: return OccupantGlyphShape::MaintenanceWrench;
    }
    return OccupantGlyphShape::StandardCircle;
}

core::Status OccupancyRenderer::on_occupancy_updated(
    const sensors::OccupancyIntelligenceSnapshot& snapshot) {
    std::lock_guard<std::mutex> lock(mutex_);
    latest_snapshot_ = snapshot;

    // Seed/append bounded ring-buffer breadcrumbs per active track
    for (const auto& rec : snapshot.tracks) {
        auto& deque_ref = breadcrumb_trails_[rec.track_id];
        if (!rec.history.empty()) {
            // Merge any historical points if deque is empty, otherwise append latest position
            if (deque_ref.empty()) {
                const std::size_t start_idx =
                    rec.history.size() > kMaxBreadcrumbPointsPerTrack
                        ? (rec.history.size() - kMaxBreadcrumbPointsPerTrack)
                        : 0U;
                for (std::size_t i = start_idx; i < rec.history.size(); ++i) {
                    deque_ref.push_back(rec.history[i].position);
                }
            }
        }
        if (deque_ref.empty() || !(deque_ref.back() == rec.current_position)) {
            deque_ref.push_back(rec.current_position);
        }
        while (deque_ref.size() > kMaxBreadcrumbPointsPerTrack) {
            deque_ref.pop_front();
        }
    }
    return core::Status::success();
}

std::size_t OccupancyRenderer::cached_trail_length(std::uint64_t track_id) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = breadcrumb_trails_.find(track_id);
    return it == breadcrumb_trails_.end() ? 0U : it->second.size();
}

OccupancyRenderFrame OccupancyRenderer::build_occupancy_visuals(
    const time::Timestamp& now,
    double anim_phase) const {
    std::lock_guard<std::mutex> lock(mutex_);
    OccupancyRenderFrame out;
    out.generated_at = now;
    out.anim_phase = std::clamp(anim_phase, 0.0, 1.0);
    out.active_floor_filter = floor_filter_;
    out.active_role_filter = role_filter_;

    if (!latest_snapshot_.has_value()) {
        return out;
    }

    out.snapshot_sequence = latest_snapshot_->snapshot_sequence;
    const float pulse = 0.5f + 0.5f * static_cast<float>(std::sin(out.anim_phase * 6.2831853));

    for (const auto& rec : latest_snapshot_->tracks) {
        if (rec.evacuated) {
            continue;
        }
        if (floor_filter_.has_value() && rec.floor_id.value() != *floor_filter_) {
            continue;
        }
        if (role_filter_.has_value() && rec.role != *role_filter_) {
            continue;
        }

        const bool trapped_or_stalled =
            (rec.movement_state == sensors::MovementState::Trapped ||
             rec.movement_state == sensors::MovementState::Stalled);
        const bool vulnerable = sensors::is_vulnerable_role(rec.role);

        OccupantVisualState vis;
        vis.track_id = rec.track_id;
        vis.role = rec.role;
        vis.glyph_shape = shape_for(rec.role);
        vis.group_count = std::max(1U, rec.group_count);
        vis.floor_id = rec.floor_id.value();
        vis.zone_id = rec.zone_id.value();
        vis.room_id = rec.room_id.value();
        vis.position = rec.current_position;
        vis.speed_m_per_s = rec.speed_m_per_s;
        vis.heading_deg = rec.heading_deg;
        vis.confidence = rec.confidence;
        vis.movement_state = rec.movement_state;
        vis.stale = rec.stale;
        vis.trapped_or_stalled = trapped_or_stalled;
        vis.vulnerable = vulnerable;
        vis.requires_assistance = rec.requires_assistance;
        vis.simulated = rec.simulated;
        vis.evacuated = rec.evacuated;
        vis.epistemic = map_occupant_epistemic(rec);
        vis.destination_label = rec.destination_label;
        vis.estimated_eta_s = rec.estimated_eta_s;
        vis.evacuation_priority_score = rec.evacuation_priority_score;
        vis.label = build_occupant_label(rec, trapped_or_stalled);

        ColorRgba col = role_base_color(rec.role);
        if (rec.stale) {
            col = palette::kUnknownStale;
        } else if (trapped_or_stalled) {
            col = palette::kDanger;
        }
        // Confidence modulates opacity within a readable [0.35, 1.0] floor
        col.a *= static_cast<float>(std::clamp(0.35 + 0.65 * rec.confidence, 0.35, 1.0));
        vis.glyph_color = col;

        ++out.total_rendered_tracks;
        out.group_total_people += static_cast<std::size_t>(vis.group_count);
        if (trapped_or_stalled) {
            ++out.trapped_or_stalled_count;
            out.trapped_halo_meshes.push_back(build_pulsing_halo(rec.current_position, pulse, rec.track_id));
        }
        if (vulnerable) {
            ++out.vulnerable_count;
        }

        out.glyph_meshes.push_back(
            build_role_glyph(vis.glyph_shape, rec.current_position, vis.group_count, col, rec.track_id));

        // Historical trail lines (merge cached deque or track history)
        const auto trail_it = breadcrumb_trails_.find(rec.track_id);
        if (trail_it != breadcrumb_trails_.end() && trail_it->second.size() >= 2U) {
            ColorRgba trail_col = col;
            trail_col.a = 0.55f;
            for (std::size_t i = 1U; i < trail_it->second.size(); ++i) {
                out.historical_trail_lines.push_back(
                    {trail_it->second[i - 1U], trail_it->second[i], trail_col, rec.track_id,
                     layer_bit(TwinLayer::Occupants)});
            }
        } else if (rec.history.size() >= 2U) {
            ColorRgba trail_col = col;
            trail_col.a = 0.55f;
            for (std::size_t i = 1U; i < rec.history.size(); ++i) {
                out.historical_trail_lines.push_back(
                    {rec.history[i - 1U].position, rec.history[i].position, trail_col, rec.track_id,
                     layer_bit(TwinLayer::Occupants)});
            }
        }

        // Predicted trajectory path lines (10s -> 30s -> 60s)
        if (!rec.predicted_positions.empty()) {
            geometry::Point3D prev = rec.current_position;
            ColorRgba pred_col = trapped_or_stalled ? palette::kWarning : palette::kEscapeGreen;
            for (const auto& pt : rec.predicted_positions) {
                pred_col.a = static_cast<float>(std::clamp(0.25 + 0.65 * pt.confidence, 0.25, 0.90));
                out.predicted_path_lines.push_back(
                    {prev, pt.predicted_position, pred_col, rec.track_id,
                     layer_bit(TwinLayer::Occupants)});
                prev = pt.predicted_position;
            }
        }

        // Destination vector
        if (rec.destination_position.has_value()) {
            ColorRgba dest_col = palette::kSelectedCyan;
            dest_col.a = 0.45f;
            out.destination_lines.push_back(
                {rec.current_position, *rec.destination_position, dest_col, rec.track_id,
                 layer_bit(TwinLayer::EscapeRoutes)});
        }

        // Entity label
        TwinLabelItem lbl;
        lbl.node_id = rec.track_id;
        lbl.floor_id = rec.floor_id.value();
        lbl.world_position = {rec.current_position.x, rec.current_position.y,
                              rec.current_position.z + 2.05};
        lbl.text = vis.label;
        lbl.epistemic = vis.epistemic;
        lbl.color = trapped_or_stalled ? palette::kDanger : col;
        out.labels.push_back(std::move(lbl));

        out.occupants.push_back(std::move(vis));
    }

    // Crowd density / congestion zone heatmap overlays
    for (const auto& zs : latest_snapshot_->zone_summaries) {
        if (floor_filter_.has_value() && zs.floor_id.value() != *floor_filter_) {
            continue;
        }
        const std::uint32_t headcount =
            zs.total_people + zs.visitors + zs.disabled + zs.children + zs.patients +
            zs.security + zs.maintenance + zs.firefighters;
        if (headcount == 0U) {
            continue;
        }

        const std::uint64_t rid = zs.room_id.value();
        const std::uint64_t fid = zs.floor_id.value();
        double z = static_cast<double>(fid > 0U ? fid - 1U : 0U) * 3.2;
        double area_m2 = 25.0;
        std::vector<geometry::Point2D> poly;
        if (const auto git = room_geom_.find(rid); git != room_geom_.end()) {
            z = git->second.elevation_m;
            area_m2 = std::max(1.0, git->second.area_m2);
            poly = git->second.boundary;
        } else {
            poly = fallback_zone_poly(rid, z);
        }

        const double density = static_cast<double>(headcount) / area_m2;
        const bool congested = (headcount >= congestion_threshold_) || (density >= 0.35) ||
                               (zs.stalled_or_trapped >= 2U);
        const float intensity = static_cast<float>(
            std::clamp(static_cast<double>(headcount) /
                           static_cast<double>(std::max(1U, congestion_threshold_ * 2U)),
                       0.0, 1.0));
        ColorRgba hcol = congested ? palette::kWarning : palette::kPrimary;
        if (zs.stalled_or_trapped > 0U && congested) {
            hcol = palette::kDanger;
        }
        hcol.a = std::min(0.40f, 0.12f + 0.28f * intensity);

        CongestionZoneVisual cz;
        cz.floor_id = fid;
        cz.zone_id = zs.zone_id.value();
        cz.room_id = rid;
        cz.headcount = headcount;
        cz.stalled_or_trapped = zs.stalled_or_trapped;
        cz.vulnerable_count = zs.disabled + zs.children + zs.patients;
        cz.density_ratio = density;
        cz.congested = congested;
        cz.heat_color = hcol;

        if (congested) {
            ++out.congested_zone_count;
        }
        out.congestion_meshes.push_back(MeshBuilder::build_room_floor(poly, z + 0.04, hcol, rid));
        out.congestion_zones.push_back(cz);
    }

    return out;
}

} // namespace firevision::digital_twin
