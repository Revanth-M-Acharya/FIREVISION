#include "firevision/digital_twin/visualizers/fire_renderer.hpp"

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

ColorRgba thermal_ramp(double temp_k) noexcept {
    const float t = static_cast<float>(std::clamp((temp_k - 295.0) / 500.0, 0.0, 1.0));
    // Translucent thermal gradient capped <= 0.42f so underlying exits & routes remain clear.
    const float alpha = std::min(0.42f, 0.12f + 0.30f * t);
    const float r = std::clamp(0.25f + 0.75f * t, 0.0f, 1.0f);
    const float g = std::clamp(0.80f - 0.65f * t, 0.0f, 1.0f);
    const float b = std::clamp(0.35f - 0.35f * t, 0.0f, 1.0f);
    return ColorRgba{r, g, b, alpha};
}

ColorRgba smoke_ramp(double density) noexcept {
    const float s = static_cast<float>(std::clamp(density / 2.5, 0.0, 1.0));
    const float alpha = std::min(0.44f, 0.08f + 0.36f * s);
    return ColorRgba{0.48f - 0.18f * s, 0.53f - 0.20f * s, 0.60f - 0.22f * s, alpha};
}

std::vector<geometry::Point2D> fallback_boundary(std::uint64_t room_id) {
    const double ox = static_cast<double>(room_id % 10U) * 5.0;
    const double oy = static_cast<double>((room_id / 10U) % 10U) * 5.0;
    return {{ox, oy}, {ox + 4.0, oy}, {ox + 4.0, oy + 4.0}, {ox, oy + 4.0}};
}

geometry::Point3D poly_center(const std::vector<geometry::Point2D>& poly, double z) noexcept {
    if (poly.empty()) {
        return {0.0, 0.0, z};
    }
    double sx = 0.0;
    double sy = 0.0;
    for (const auto& p : poly) {
        sx += p.x;
        sy += p.y;
    }
    const double n = static_cast<double>(poly.size());
    return {sx / n, sy / n, z};
}

} // namespace

FireSmokeRenderFrame::FireSmokeRenderFrame(const FireSmokeRenderFrame& other)
    : generated_at(other.generated_at),
      active_horizon(other.active_horizon),
      anim_phase(other.anim_phase),
      active_floor_filter(other.active_floor_filter),
      affected_rooms(other.affected_rooms),
      flashover_count(other.flashover_count),
      backdraft_count(other.backdraft_count) {
    copy_vec(cells, other.cells);
    copy_vec(thermal_meshes, other.thermal_meshes);
    copy_vec(smoke_meshes, other.smoke_meshes);
    copy_vec(warning_beacons, other.warning_beacons);
    copy_vec(spread_contour_lines, other.spread_contour_lines);
    copy_vec(airflow_lines, other.airflow_lines);
    copy_vec(barrier_lines, other.barrier_lines);
    copy_vec(labels, other.labels);
}

FireSmokeRenderFrame& FireSmokeRenderFrame::operator=(const FireSmokeRenderFrame& other) {
    if (this == &other) {
        return *this;
    }
    generated_at = other.generated_at;
    active_horizon = other.active_horizon;
    anim_phase = other.anim_phase;
    active_floor_filter = other.active_floor_filter;
    affected_rooms = other.affected_rooms;
    flashover_count = other.flashover_count;
    backdraft_count = other.backdraft_count;
    copy_vec(cells, other.cells);
    copy_vec(thermal_meshes, other.thermal_meshes);
    copy_vec(smoke_meshes, other.smoke_meshes);
    copy_vec(warning_beacons, other.warning_beacons);
    copy_vec(spread_contour_lines, other.spread_contour_lines);
    copy_vec(airflow_lines, other.airflow_lines);
    copy_vec(barrier_lines, other.barrier_lines);
    copy_vec(labels, other.labels);
    return *this;
}

FireRenderer::FireRenderer(std::string renderer_id)
    : id_(renderer_id.empty() ? "dt-fire-renderer" : std::move(renderer_id)) {}

void FireRenderer::set_room_geometry(RoomHeatGeometry geom) {
    std::lock_guard<std::mutex> lock(mutex_);
    room_geom_[geom.room_id] = std::move(geom);
}

void FireRenderer::upsert_fire_barrier(FireBarrierVisual barrier) {
    std::lock_guard<std::mutex> lock(mutex_);
    barriers_[barrier.barrier_id] = std::move(barrier);
}

void FireRenderer::upsert_ventilation_flow(VentilationFlowVisual flow) {
    std::lock_guard<std::mutex> lock(mutex_);
    flows_[flow.flow_id] = std::move(flow);
}

void FireRenderer::set_horizon(sensors::PredictionHorizon horizon) {
    std::lock_guard<std::mutex> lock(mutex_);
    active_horizon_ = horizon;
}

void FireRenderer::set_floor_filter(std::optional<std::uint64_t> floor_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    floor_filter_ = floor_id;
}

core::Status FireRenderer::on_fire_prediction_updated(
    const sensors::FirePredictionResult& result) {
    std::lock_guard<std::mutex> lock(mutex_);
    latest_prediction_ = result;
    return core::Status::success();
}

core::Status FireRenderer::on_hazard_updated(const sensors::BuildingHazardSnapshot& snapshot) {
    std::lock_guard<std::mutex> lock(mutex_);
    latest_hazard_ = snapshot;
    return core::Status::success();
}

FireSmokeRenderFrame FireRenderer::build_frame(const time::Timestamp& now,
                                               double anim_phase) const {
    std::lock_guard<std::mutex> lock(mutex_);
    FireSmokeRenderFrame out;
    out.generated_at = now;
    out.active_horizon = active_horizon_;
    out.anim_phase = std::clamp(anim_phase, 0.0, 1.0);
    out.active_floor_filter = floor_filter_;

    const float pulse = 0.5f + 0.5f * static_cast<float>(std::sin(out.anim_phase * 6.2831853));

    if (latest_prediction_.has_value()) {
        if (const auto* hp = latest_prediction_->horizon_prediction(active_horizon_)) {
            for (const auto& rp : hp->room_predictions) {
                const std::uint64_t rid = rp.room_id.value();
                const std::uint64_t fid = rp.floor_id.value();
                if (floor_filter_.has_value() && fid != *floor_filter_) {
                    continue;
                }

                std::vector<geometry::Point2D> poly;
                double z = static_cast<double>(fid > 0U ? fid - 1U : 0U) * 3.2;
                if (const auto git = room_geom_.find(rid); git != room_geom_.end()) {
                    poly = git->second.boundary;
                    z = git->second.elevation_m;
                } else {
                    poly = fallback_boundary(rid);
                }

                FireHeatmapCell cell;
                cell.room_id = rid;
                cell.floor_id = fid;
                cell.zone_id = rp.zone_id.value();
                cell.elevation_m = z;
                cell.temperature_k = rp.predicted_temperature_k;
                cell.smoke_density = rp.predicted_smoke_density;
                cell.heat_flux_kw_m2 = rp.predicted_heat_flux_kw_m2;
                cell.burn_intensity = std::clamp(rp.predicted_heat_flux_kw_m2 / 25.0, 0.0, 1.0);
                cell.flashover_risk = rp.flashover_risk;
                cell.backdraft_risk =
                    std::clamp((rp.predicted_temperature_k - 520.0) / 250.0, 0.0, 1.0) *
                    std::clamp(rp.predicted_smoke_density / 1.5, 0.0, 1.0);
                cell.flashover_alert = (cell.flashover_risk >= 0.65);
                cell.backdraft_alert = (cell.backdraft_risk >= 0.55);
                cell.heat_color = thermal_ramp(cell.temperature_k);
                cell.smoke_color = smoke_ramp(cell.smoke_density);

                if (rp.affected || cell.heat_flux_kw_m2 > 2.0) {
                    ++out.affected_rooms;
                }
                if (cell.flashover_alert) {
                    ++out.flashover_count;
                }
                if (cell.backdraft_alert) {
                    ++out.backdraft_count;
                }

                out.thermal_meshes.push_back(
                    MeshBuilder::build_room_floor(poly, z + 0.05, cell.heat_color, rid));
                if (cell.smoke_density > 0.05) {
                    const double plume_h = 0.6 + 1.8 * std::clamp(cell.smoke_density / 2.0, 0.0, 1.0);
                    const auto ctr = poly_center(poly, z + 0.3);
                    out.smoke_meshes.push_back(MeshBuilder::build_box(
                        {ctr.x - 1.2, ctr.y - 1.2, z + 0.2},
                        {ctr.x + 1.2, ctr.y + 1.2, z + 0.2 + plume_h}, cell.smoke_color, rid));
                }

                // Animated fire spread wavefront perimeter
                if (rp.affected && poly.size() >= 3U) {
                    const ColorRgba wf_c{
                        palette::kDanger.r, palette::kWarning.g * (0.4f + 0.6f * pulse), 0.1f,
                        0.75f + 0.25f * pulse};
                    for (std::size_t i = 0U; i < poly.size(); ++i) {
                        const auto& a = poly[i];
                        const auto& b = poly[(i + 1U) % poly.size()];
                        out.spread_contour_lines.push_back(
                            {{a.x, a.y, z + 0.12}, {b.x, b.y, z + 0.12}, wf_c, rid,
                             layer_bit(TwinLayer::FireSmoke)});
                    }
                }

                if (cell.flashover_alert || cell.backdraft_alert) {
                    const auto ctr = poly_center(poly, z + 1.4);
                    const ColorRgba bc = cell.flashover_alert ? palette::kDanger : palette::kWarning;
                    out.warning_beacons.push_back(MeshBuilder::build_box(
                        {ctr.x - 0.35, ctr.y - 0.35, ctr.z - 0.35},
                        {ctr.x + 0.35, ctr.y + 0.35, ctr.z + 0.35}, bc, rid));

                    TwinLabelItem lbl;
                    lbl.node_id = rid;
                    lbl.floor_id = fid;
                    lbl.world_position = {ctr.x, ctr.y, ctr.z + 0.5};
                    lbl.text = cell.flashover_alert ? "FLASHOVER_WARN" : "BACKDRAFT_WARN";
                    lbl.epistemic = EpistemicVisualStatus::Known;
                    lbl.color = bc;
                    out.labels.push_back(std::move(lbl));
                }

                out.cells.push_back(std::move(cell));
            }
        }
    }

    // Ventilation airflow vectors
    for (const auto& [fid_k, fl] : flows_) {
        (void)fid_k;
        if (floor_filter_.has_value() && fl.floor_id != *floor_filter_) {
            continue;
        }
        const geometry::Point3D tip{
            fl.origin.x + fl.velocity_mps.dx * 1.5,
            fl.origin.y + fl.velocity_mps.dy * 1.5,
            fl.origin.z + fl.velocity_mps.dz * 1.5};
        out.airflow_lines.push_back(
            {fl.origin, tip, ColorRgba{0.35f, 0.85f, 0.98f, 0.85f}, fl.flow_id,
             layer_bit(TwinLayer::FireSmoke)});
    }

    // Fire barriers
    for (const auto& [bid, bar] : barriers_) {
        (void)bid;
        if (floor_filter_.has_value() && bar.floor_id != *floor_filter_) {
            continue;
        }
        const double z = static_cast<double>(bar.floor_id > 0U ? bar.floor_id - 1U : 0U) * 3.2 + 0.2;
        const ColorRgba bc = bar.intact ? palette::kSuccess : palette::kDanger;
        out.barrier_lines.push_back(
            {{bar.start.x, bar.start.y, z}, {bar.end.x, bar.end.y, z}, bc, bar.barrier_id,
             layer_bit(TwinLayer::Walls)});
    }

    return out;
}

} // namespace firevision::digital_twin
