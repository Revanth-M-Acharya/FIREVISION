#include "firevision/digital_twin/visualizers/decision_renderer.hpp"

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

ColorRgba actuator_color(sensors::IsolationActuatorKind kind,
                         sensors::TacticalPriorityTier prio) noexcept {
    if (prio == sensors::TacticalPriorityTier::CriticalLifeSafety ||
        prio == sensors::TacticalPriorityTier::Immediate) {
        return palette::kDanger;
    }
    switch (kind) {
        case sensors::IsolationActuatorKind::FireDoor:
            return palette::kWarning;
        case sensors::IsolationActuatorKind::HvacSmokeDamper:
            return ColorRgba{0.32f, 0.84f, 0.96f, 0.96f};
        case sensors::IsolationActuatorKind::ElectricalBreaker:
            return ColorRgba{0.96f, 0.78f, 0.14f, 0.96f};
        case sensors::IsolationActuatorKind::GasShutoffValve:
            return palette::kDanger;
        case sensors::IsolationActuatorKind::WaterMainValve:
            return palette::kPrimary;
    }
    return palette::kWarning;
}

TwinMeshData build_actuator_glyph(sensors::IsolationActuatorKind kind,
                                  const geometry::Point3D& p,
                                  const ColorRgba& col,
                                  std::uint64_t directive_id) {
    switch (kind) {
        case sensors::IsolationActuatorKind::FireDoor:
            return MeshBuilder::build_box({p.x - 0.55, p.y - 0.14, p.z + 0.10},
                                          {p.x + 0.55, p.y + 0.14, p.z + 2.10}, col, directive_id);
        case sensors::IsolationActuatorKind::HvacSmokeDamper:
            return MeshBuilder::build_box({p.x - 0.42, p.y - 0.42, p.z + 2.10},
                                          {p.x + 0.42, p.y + 0.42, p.z + 2.65}, col, directive_id);
        case sensors::IsolationActuatorKind::ElectricalBreaker:
            return MeshBuilder::build_box({p.x - 0.28, p.y - 0.28, p.z + 1.00},
                                          {p.x + 0.28, p.y + 0.28, p.z + 1.85}, col, directive_id);
        case sensors::IsolationActuatorKind::GasShutoffValve:
            return MeshBuilder::build_box({p.x - 0.35, p.y - 0.35, p.z + 0.40},
                                          {p.x + 0.35, p.y + 0.35, p.z + 1.05}, col, directive_id);
        case sensors::IsolationActuatorKind::WaterMainValve:
            return MeshBuilder::build_box({p.x - 0.32, p.y - 0.32, p.z + 0.30},
                                          {p.x + 0.32, p.y + 0.32, p.z + 0.95}, col, directive_id);
    }
    return MeshBuilder::build_box({p.x - 0.3, p.y - 0.3, p.z + 0.5},
                                  {p.x + 0.3, p.y + 0.3, p.z + 1.1}, col, directive_id);
}

bool route_list_materially_same(const std::vector<sensors::RouteRecommendation>& a,
                                const std::vector<sensors::RouteRecommendation>& b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0U; i < a.size(); ++i) {
        if (a[i].source_room_id != b[i].source_room_id ||
            a[i].status != b[i].status ||
            !(a[i].waypoint_nodes == b[i].waypoint_nodes)) {
            return false;
        }
    }
    return true;
}

bool waypoints_differ(const sensors::RouteRecommendation& cur,
                      const sensors::BuildingDecisionPlan* prev_plan,
                      bool check_safe) noexcept {
    if (prev_plan == nullptr) {
        return false;
    }
    const auto& vec = check_safe ? prev_plan->safe_routes : prev_plan->best_routes;
    for (const auto& pr : vec) {
        if (pr.source_room_id == cur.source_room_id) {
            return !(pr.waypoint_nodes == cur.waypoint_nodes) ||
                   pr.status != cur.status;
        }
    }
    return false;
}

} // namespace

DecisionRenderFrame::DecisionRenderFrame(const DecisionRenderFrame& other)
    : generated_at(other.generated_at),
      plan_sequence(other.plan_sequence),
      plan_revision(other.plan_revision),
      overall_threat(other.overall_threat),
      replan_triggered(other.replan_triggered),
      anim_phase(other.anim_phase),
      active_floor_filter(other.active_floor_filter),
      best_route_count(other.best_route_count),
      safe_route_count(other.safe_route_count),
      blocked_route_count(other.blocked_route_count),
      isolation_count(other.isolation_count),
      mission_count(other.mission_count),
      replan_diff_count(other.replan_diff_count),
      command_suggestion_count(other.command_suggestion_count) {
    copy_vec(route_summaries, other.route_summaries);
    copy_vec(blocked_segments, other.blocked_segments);
    copy_vec(isolations, other.isolations);
    copy_vec(best_route_lines, other.best_route_lines);
    copy_vec(safe_route_lines, other.safe_route_lines);
    copy_vec(blocked_route_lines, other.blocked_route_lines);
    copy_vec(replan_diff_lines, other.replan_diff_lines);
    copy_vec(mission_route_lines, other.mission_route_lines);
    copy_vec(safe_shield_meshes, other.safe_shield_meshes);
    copy_vec(blocked_marker_meshes, other.blocked_marker_meshes);
    copy_vec(isolation_meshes, other.isolation_meshes);
    copy_vec(replan_badge_meshes, other.replan_badge_meshes);
    copy_vec(labels, other.labels);
}

DecisionRenderFrame& DecisionRenderFrame::operator=(const DecisionRenderFrame& other) {
    if (this == &other) {
        return *this;
    }
    generated_at = other.generated_at;
    plan_sequence = other.plan_sequence;
    plan_revision = other.plan_revision;
    overall_threat = other.overall_threat;
    replan_triggered = other.replan_triggered;
    anim_phase = other.anim_phase;
    active_floor_filter = other.active_floor_filter;
    best_route_count = other.best_route_count;
    safe_route_count = other.safe_route_count;
    blocked_route_count = other.blocked_route_count;
    isolation_count = other.isolation_count;
    mission_count = other.mission_count;
    replan_diff_count = other.replan_diff_count;
    command_suggestion_count = other.command_suggestion_count;
    copy_vec(route_summaries, other.route_summaries);
    copy_vec(blocked_segments, other.blocked_segments);
    copy_vec(isolations, other.isolations);
    copy_vec(best_route_lines, other.best_route_lines);
    copy_vec(safe_route_lines, other.safe_route_lines);
    copy_vec(blocked_route_lines, other.blocked_route_lines);
    copy_vec(replan_diff_lines, other.replan_diff_lines);
    copy_vec(mission_route_lines, other.mission_route_lines);
    copy_vec(safe_shield_meshes, other.safe_shield_meshes);
    copy_vec(blocked_marker_meshes, other.blocked_marker_meshes);
    copy_vec(isolation_meshes, other.isolation_meshes);
    copy_vec(replan_badge_meshes, other.replan_badge_meshes);
    copy_vec(labels, other.labels);
    return *this;
}

DecisionRenderer::DecisionRenderer(std::string renderer_id)
    : id_(renderer_id.empty() ? "dt-decision-renderer" : std::move(renderer_id)) {}

void DecisionRenderer::register_node(const sensors::DecisionGraphNode& node) {
    std::lock_guard<std::mutex> lock(mutex_);
    DecisionNodeVisualAnchor a;
    a.node_id = node.node_id;
    a.room_id = node.room_id.value();
    a.floor_id = node.floor_id.value();
    a.position = node.position;
    a.kind = node.kind;
    a.is_exit = node.is_exit;
    nodes_[a.node_id] = a;
    if (a.room_id != 0U) {
        rooms_[a.room_id] = a;
    }
}

void DecisionRenderer::set_room_position(std::uint64_t room_id,
                                         std::uint64_t floor_id,
                                         geometry::Point3D position) {
    std::lock_guard<std::mutex> lock(mutex_);
    DecisionNodeVisualAnchor a;
    a.node_id = room_id;
    a.room_id = room_id;
    a.floor_id = floor_id;
    a.position = position;
    rooms_[room_id] = a;
}

void DecisionRenderer::set_floor_filter(std::optional<std::uint64_t> floor_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    floor_filter_ = floor_id;
}

void DecisionRenderer::set_layer_toggles(bool show_best,
                                         bool show_safe,
                                         bool show_blocked) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    show_best_ = show_best;
    show_safe_ = show_safe;
    show_blocked_ = show_blocked;
}

core::Status DecisionRenderer::on_decision_plan_updated(
    const sensors::BuildingDecisionPlan& plan) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (latest_plan_.has_value() &&
        (!route_list_materially_same(plan.best_routes, latest_plan_->best_routes) ||
         !route_list_materially_same(plan.safe_routes, latest_plan_->safe_routes))) {
        previous_plan_ = latest_plan_;
    }
    latest_plan_ = plan;
    return core::Status::success();
}

core::Status DecisionRenderer::on_risk_assessed(
    const sensors::BuildingRiskAssessment& assessment) {
    std::lock_guard<std::mutex> lock(mutex_);
    latest_risk_ = assessment;
    return core::Status::success();
}

geometry::Point3D DecisionRenderer::resolve_node_pos_locked(
    std::uint64_t node_id,
    std::uint64_t fallback_room_id) const noexcept {
    if (const auto it = nodes_.find(node_id); it != nodes_.end()) {
        return it->second.position;
    }
    if (const auto rit = rooms_.find(fallback_room_id); rit != rooms_.end()) {
        return rit->second.position;
    }
    const double ox = static_cast<double>((node_id % 16U)) * 4.0 + 2.0;
    const double oy = static_cast<double>((node_id / 16U) % 16U) * 4.0 + 2.0;
    return {ox, oy, 0.25};
}

geometry::Point3D DecisionRenderer::resolve_room_pos_locked(std::uint64_t room_id) const noexcept {
    if (const auto rit = rooms_.find(room_id); rit != rooms_.end()) {
        return rit->second.position;
    }
    const double ox = static_cast<double>((room_id % 16U)) * 4.0 + 2.0;
    const double oy = static_cast<double>((room_id / 16U) % 16U) * 4.0 + 2.0;
    return {ox, oy, 0.25};
}

std::uint64_t DecisionRenderer::resolve_room_floor_locked(std::uint64_t room_id) const noexcept {
    if (const auto rit = rooms_.find(room_id); rit != rooms_.end()) {
        return rit->second.floor_id;
    }
    return 1U;
}

DecisionRenderFrame DecisionRenderer::build_decision_visuals(
    const time::Timestamp& now,
    double anim_phase) const {
    std::lock_guard<std::mutex> lock(mutex_);
    DecisionRenderFrame out;
    out.generated_at = now;
    out.anim_phase = std::clamp(anim_phase, 0.0, 1.0);
    out.active_floor_filter = floor_filter_;

    const sensors::BuildingDecisionPlan* prev_ptr =
        previous_plan_.has_value() ? &(*previous_plan_) : nullptr;

    if (latest_risk_.has_value()) {
        out.command_suggestion_count = latest_risk_->command_suggestions.size();
        for (const auto& cmd : latest_risk_->command_suggestions) {
            const std::uint64_t fid = cmd.floor_id.value();
            if (floor_filter_.has_value() && fid != *floor_filter_) {
                continue;
            }
            const auto pos = resolve_room_pos_locked(cmd.room_id.value());
            TwinLabelItem lbl;
            lbl.node_id = cmd.suggestion_id;
            lbl.floor_id = fid;
            lbl.world_position = {pos.x, pos.y, pos.z + 2.40};
            lbl.text = "CMD: " + cmd.command_text;
            lbl.epistemic = EpistemicVisualStatus::Inferred;
            lbl.color = palette::kWarning;
            out.labels.push_back(std::move(lbl));
        }
    }

    if (!latest_plan_.has_value()) {
        return out;
    }

    const auto& plan = *latest_plan_;
    out.plan_sequence = plan.plan_sequence;
    out.plan_revision = plan.plan_revision;
    out.overall_threat = plan.overall_threat;
    out.replan_triggered = plan.replan_triggered;

    const float pulse = 0.5f + 0.5f * static_cast<float>(std::sin(out.anim_phase * 6.2831853));

    auto emit_route = [&](const sensors::RouteRecommendation& route,
                          bool is_safe_route,
                          std::vector<TwinLineSegment>& line_dst,
                          ColorRgba base_col,
                          double z_offset) {
        const std::uint64_t src_rid = route.source_room_id.value();
        if (floor_filter_.has_value() && resolve_room_floor_locked(src_rid) != *floor_filter_) {
            return;
        }
        const bool is_diff = waypoints_differ(route, prev_ptr, is_safe_route);

        RouteRibbonVisual rv;
        rv.route_id = route.route_id;
        rv.source_room_id = src_rid;
        rv.profile = route.profile;
        rv.status = route.status;
        rv.passable = route.passable;
        rv.is_replan_diff = is_diff;
        rv.total_distance_m = route.total_distance_m;
        rv.estimated_travel_time_s = route.estimated_travel_time_s;
        rv.max_segment_hazard = route.max_segment_hazard;
        rv.color = is_diff ? palette::kWarning : base_col;
        out.route_summaries.push_back(rv);

        if (is_safe_route) {
            ++out.safe_route_count;
        } else {
            ++out.best_route_count;
        }
        if (is_diff) {
            ++out.replan_diff_count;
        }

        if (route.waypoint_nodes.size() >= 2U) {
            for (std::size_t i = 1U; i < route.waypoint_nodes.size(); ++i) {
                const std::uint64_t n0 = route.waypoint_nodes[i - 1U];
                const std::uint64_t n1 = route.waypoint_nodes[i];
                const std::uint64_t r0 = (i - 1U < route.waypoint_rooms.size())
                                             ? route.waypoint_rooms[i - 1U].value()
                                             : src_rid;
                const std::uint64_t r1 = (i < route.waypoint_rooms.size())
                                             ? route.waypoint_rooms[i].value()
                                             : src_rid;
                geometry::Point3D p0 = resolve_node_pos_locked(n0, r0);
                geometry::Point3D p1 = resolve_node_pos_locked(n1, r1);
                p0.z += z_offset;
                p1.z += z_offset;
                line_dst.push_back({p0, p1, base_col, route.route_id, layer_bit(TwinLayer::Decisions)});
                if (is_diff) {
                    ColorRgba dcol = palette::kWarning;
                    dcol.a = 0.70f + 0.30f * pulse;
                    geometry::Point3D dp0{p0.x, p0.y, p0.z + 0.14};
                    geometry::Point3D dp1{p1.x, p1.y, p1.z + 0.14};
                    out.replan_diff_lines.push_back(
                        {dp0, dp1, dcol, route.route_id, layer_bit(TwinLayer::Decisions)});
                }
            }

            if (is_diff) {
                const geometry::Point3D mp =
                    resolve_node_pos_locked(route.waypoint_nodes.front(), src_rid);
                out.replan_badge_meshes.push_back(MeshBuilder::build_box(
                    {mp.x - 0.32, mp.y - 0.32, mp.z + 1.4},
                    {mp.x + 0.32, mp.y + 0.32, mp.z + 1.9}, palette::kWarning, route.route_id));
            }
            if (is_safe_route && route.passable) {
                const geometry::Point3D ep =
                    resolve_node_pos_locked(route.waypoint_nodes.back(), src_rid);
                out.safe_shield_meshes.push_back(MeshBuilder::build_box(
                    {ep.x - 0.35, ep.y - 0.35, ep.z + 0.2},
                    {ep.x + 0.35, ep.y + 0.35, ep.z + 1.1}, palette::kEscapeGreen, route.route_id));
            }
        }
    };

    if (show_best_) {
        for (const auto& br : plan.best_routes) {
            emit_route(br, false, out.best_route_lines, palette::kPrimary, 0.24);
        }
    }
    if (show_safe_) {
        for (const auto& sr : plan.safe_routes) {
            emit_route(sr, true, out.safe_route_lines, palette::kEscapeGreen, 0.34);
        }
    }

    if (show_blocked_) {
        for (const auto& blk : plan.blocked_routes) {
            if (floor_filter_.has_value() &&
                resolve_room_floor_locked(blk.from_room_id.value()) != *floor_filter_) {
                continue;
            }
            ++out.blocked_route_count;

            BlockedSegmentVisual bv;
            bv.edge_id = blk.edge_id;
            bv.from_room_id = blk.from_room_id.value();
            bv.to_room_id = blk.to_room_id.value();
            bv.cause = blk.block_cause;
            bv.hazard_score = blk.hazard_score;
            bv.color = palette::kDanger;
            out.blocked_segments.push_back(bv);

            const geometry::Point3D p0 =
                resolve_node_pos_locked(blk.from_node, blk.from_room_id.value());
            const geometry::Point3D p1 =
                resolve_node_pos_locked(blk.to_node, blk.to_room_id.value());
            const geometry::Point3D mid{0.5 * (p0.x + p1.x), 0.5 * (p0.y + p1.y),
                                        0.5 * (p0.z + p1.z) + 0.4};

            out.blocked_route_lines.push_back(
                {{p0.x, p0.y, p0.z + 0.4}, {p1.x, p1.y, p1.z + 0.4}, palette::kDanger, blk.edge_id,
                 layer_bit(TwinLayer::Decisions)});
            // Cross-hatch X perpendicular bar at midpoint
            out.blocked_route_lines.push_back(
                {{mid.x - 0.45, mid.y - 0.45, mid.z + 0.3},
                 {mid.x + 0.45, mid.y + 0.45, mid.z + 0.3},
                 palette::kDanger, blk.edge_id, layer_bit(TwinLayer::Decisions)});
            out.blocked_route_lines.push_back(
                {{mid.x - 0.45, mid.y + 0.45, mid.z + 0.3},
                 {mid.x + 0.45, mid.y - 0.45, mid.z + 0.3},
                 palette::kDanger, blk.edge_id, layer_bit(TwinLayer::Decisions)});

            out.blocked_marker_meshes.push_back(MeshBuilder::build_box(
                {mid.x - 0.35, mid.y - 0.35, mid.z},
                {mid.x + 0.35, mid.y + 0.35, mid.z + 0.65}, palette::kDanger, blk.edge_id));

            TwinLabelItem lbl;
            lbl.node_id = blk.edge_id;
            lbl.floor_id = resolve_room_floor_locked(blk.from_room_id.value());
            lbl.world_position = {mid.x, mid.y, mid.z + 0.9};
            lbl.text = std::string("BLOCKED: ") + sensors::to_string(blk.block_cause);
            lbl.epistemic = EpistemicVisualStatus::Known;
            lbl.color = palette::kDanger;
            out.labels.push_back(std::move(lbl));
        }
    }

    // Isolation actuators
    for (const auto& iso : plan.isolation_directives) {
        const std::uint64_t fid = resolve_room_floor_locked(iso.target_room_id.value());
        if (floor_filter_.has_value() && fid != *floor_filter_) {
            continue;
        }
        ++out.isolation_count;
        const geometry::Point3D pos = resolve_room_pos_locked(iso.target_room_id.value());
        const ColorRgba col = actuator_color(iso.actuator_kind, iso.priority);

        IsolationActuatorVisual iv;
        iv.directive_id = iso.directive_id;
        iv.actuator_kind = iso.actuator_kind;
        iv.target_room_id = iso.target_room_id.value();
        iv.target_infra_id = iso.target_infra_id;
        iv.isolate_now = iso.isolate_now;
        iv.priority = iso.priority;
        iv.position = pos;
        iv.color = col;
        out.isolations.push_back(iv);

        out.isolation_meshes.push_back(
            build_actuator_glyph(iso.actuator_kind, pos, col, iso.directive_id));

        TwinLabelItem lbl;
        lbl.node_id = iso.directive_id;
        lbl.floor_id = fid;
        lbl.world_position = {pos.x, pos.y, pos.z + 2.8};
        lbl.text = std::string(iso.isolate_now ? "ISOLATE: " : "OPEN: ") +
                   sensors::to_string(iso.actuator_kind);
        lbl.epistemic = EpistemicVisualStatus::Inferred;
        lbl.color = col;
        out.labels.push_back(std::move(lbl));
    }

    // Tactical mission assignments
    for (const auto& m : plan.mission_assignments) {
        const std::uint64_t fid = resolve_room_floor_locked(m.target_room_id.value());
        if (floor_filter_.has_value() && fid != *floor_filter_) {
            continue;
        }
        ++out.mission_count;
        const ColorRgba mcol = m.replanned ? palette::kWarning : palette::kSelectedCyan;
        for (std::size_t i = 1U; i < m.assigned_route.waypoint_nodes.size(); ++i) {
            geometry::Point3D p0 =
                resolve_node_pos_locked(m.assigned_route.waypoint_nodes[i - 1U], m.target_room_id.value());
            geometry::Point3D p1 =
                resolve_node_pos_locked(m.assigned_route.waypoint_nodes[i], m.target_room_id.value());
            p0.z += 0.48;
            p1.z += 0.48;
            out.mission_route_lines.push_back(
                {p0, p1, mcol, m.mission_id, layer_bit(TwinLayer::Decisions)});
        }
        if (m.replanned) {
            const geometry::Point3D tp = resolve_room_pos_locked(m.target_room_id.value());
            out.replan_badge_meshes.push_back(MeshBuilder::build_box(
                {tp.x - 0.30, tp.y - 0.30, tp.z + 1.5},
                {tp.x + 0.30, tp.y + 0.30, tp.z + 2.0}, palette::kWarning, m.mission_id));
        }
    }

    return out;
}

} // namespace firevision::digital_twin
