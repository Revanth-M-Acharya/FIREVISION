#include "firevision/digital_twin/visualizers/firefighter_renderer.hpp"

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

FirefighterAlertTier evaluate_tier(const sensors::FirefighterDigitalTwinState& ff) noexcept {
    if (ff.comms.mayday_active || ff.equipment.pass_alarm_active ||
        ff.needs_rescue_rit || ff.air_tank.vibralert_critical ||
        ff.health == sensors::FirefighterBiometricHealth::PassAlarmTriggered ||
        ff.health == sensors::FirefighterBiometricHealth::CriticalIncapacitated ||
        ff.health == sensors::FirefighterBiometricHealth::MedicalAlert ||
        ff.mission.status == sensors::FirefighterMissionStatus::EmergencyMayday ||
        ff.thermal.exposure_zone == sensors::ThermalExposureZone::FlashoverCritical ||
        ff.comms.comms_status == sensors::FirefighterCommsStatus::LostSignal ||
        ff.comms.comms_status == sensors::FirefighterCommsStatus::Mayday) {
        return FirefighterAlertTier::Critical;
    }
    if (ff.air_tank.low_air_alarm || ff.recall_recommended ||
        ff.health == sensors::FirefighterBiometricHealth::ElevatedStrain ||
        ff.health == sensors::FirefighterBiometricHealth::HeatStressWarning ||
        ff.thermal.exposure_zone == sensors::ThermalExposureZone::TurnoutLimitWarning ||
        ff.thermal.exposure_zone == sensors::ThermalExposureZone::ElevatedGearLoad ||
        ff.comms.comms_status == sensors::FirefighterCommsStatus::Degraded) {
        return FirefighterAlertTier::Warning;
    }
    return FirefighterAlertTier::Nominal;
}

ColorRgba badge_color_for(FirefighterAlertTier tier, float pulse) noexcept {
    switch (tier) {
        case FirefighterAlertTier::Nominal:
            return palette::kSelectedCyan;
        case FirefighterAlertTier::Warning:
            return palette::kWarning;
        case FirefighterAlertTier::Critical: {
            ColorRgba c = palette::kDanger;
            c.a = 0.65f + 0.35f * pulse;
            return c;
        }
    }
    return palette::kSelectedCyan;
}

ColorRgba scba_color_for(double remaining_pct, bool low_air, bool vibralert) noexcept {
    if (vibralert || remaining_pct <= 12.0) {
        return palette::kDanger;
    }
    if (low_air || remaining_pct <= 30.0) {
        return palette::kWarning;
    }
    return palette::kSuccess;
}

std::string format_hud_label(const sensors::FirefighterDigitalTwinState& ff,
                             FirefighterAlertTier tier) {
    std::ostringstream os;
    if (!ff.callsign.empty()) {
        os << ff.callsign;
    } else {
        os << "FF#" << ff.firefighter_id.value();
    }
    os << " HR:" << static_cast<long>(std::lround(ff.heart_rate_bpm))
       << " SCBA:" << static_cast<long>(std::lround(ff.air_tank.remaining_percent)) << "%("
       << static_cast<long>(std::lround(ff.air_tank.estimated_minutes_remaining)) << "m)";
    if (ff.predicted_exit_eta_s.has_value()) {
        os << " ETA:" << static_cast<long>(std::lround(*ff.predicted_exit_eta_s)) << "s";
    }
    if (ff.comms.mayday_active ||
        ff.mission.status == sensors::FirefighterMissionStatus::EmergencyMayday) {
        os << " [MAYDAY]";
    } else if (ff.equipment.pass_alarm_active) {
        os << " [PASS]";
    } else if (ff.needs_rescue_rit) {
        os << " [RIT]";
    } else if (ff.air_tank.low_air_alarm) {
        os << " [LOW_AIR]";
    } else if (ff.recall_recommended) {
        os << " [RECALL]";
    } else if (tier == FirefighterAlertTier::Warning) {
        os << " [" << sensors::to_string(ff.thermal.exposure_zone) << "]";
    }
    return os.str();
}

} // namespace

FirefighterRenderFrame::FirefighterRenderFrame(const FirefighterRenderFrame& other)
    : generated_at(other.generated_at),
      snapshot_sequence(other.snapshot_sequence),
      anim_phase(other.anim_phase),
      active_floor_filter(other.active_floor_filter),
      active_squad_filter(other.active_squad_filter),
      total_rendered_firefighters(other.total_rendered_firefighters),
      warning_count(other.warning_count),
      critical_mayday_rit_count(other.critical_mayday_rit_count),
      low_air_count(other.low_air_count),
      min_air_minutes_remaining(other.min_air_minutes_remaining) {
    copy_vec(firefighters, other.firefighters);
    copy_vec(badge_meshes, other.badge_meshes);
    copy_vec(scba_bar_meshes, other.scba_bar_meshes);
    copy_vec(alert_halo_meshes, other.alert_halo_meshes);
    copy_vec(breadcrumb_lines, other.breadcrumb_lines);
    copy_vec(mission_lines, other.mission_lines);
    copy_vec(labels, other.labels);
}

FirefighterRenderFrame& FirefighterRenderFrame::operator=(const FirefighterRenderFrame& other) {
    if (this == &other) {
        return *this;
    }
    generated_at = other.generated_at;
    snapshot_sequence = other.snapshot_sequence;
    anim_phase = other.anim_phase;
    active_floor_filter = other.active_floor_filter;
    active_squad_filter = other.active_squad_filter;
    total_rendered_firefighters = other.total_rendered_firefighters;
    warning_count = other.warning_count;
    critical_mayday_rit_count = other.critical_mayday_rit_count;
    low_air_count = other.low_air_count;
    min_air_minutes_remaining = other.min_air_minutes_remaining;
    copy_vec(firefighters, other.firefighters);
    copy_vec(badge_meshes, other.badge_meshes);
    copy_vec(scba_bar_meshes, other.scba_bar_meshes);
    copy_vec(alert_halo_meshes, other.alert_halo_meshes);
    copy_vec(breadcrumb_lines, other.breadcrumb_lines);
    copy_vec(mission_lines, other.mission_lines);
    copy_vec(labels, other.labels);
    return *this;
}

FirefighterRenderer::FirefighterRenderer(std::string renderer_id)
    : id_(renderer_id.empty() ? "dt-firefighter-renderer" : std::move(renderer_id)) {}

void FirefighterRenderer::set_room_target_position(std::uint64_t room_id,
                                                   geometry::Point3D target_pos) {
    std::lock_guard<std::mutex> lock(mutex_);
    room_targets_[room_id] = target_pos;
}

void FirefighterRenderer::set_floor_filter(std::optional<std::uint64_t> floor_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    floor_filter_ = floor_id;
}

void FirefighterRenderer::set_squad_filter(std::string squad_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    squad_filter_ = std::move(squad_id);
}

core::Status FirefighterRenderer::on_firefighter_twin_updated(
    const sensors::SquadDigitalTwinSnapshot& snapshot) {
    std::lock_guard<std::mutex> lock(mutex_);
    latest_snapshot_ = snapshot;

    for (const auto& ff : snapshot.firefighters) {
        const std::uint64_t id = ff.firefighter_id.value();
        auto& q = breadcrumb_trails_[id];
        if (q.empty() && !ff.breadcrumb_history.empty()) {
            const std::size_t start_idx =
                ff.breadcrumb_history.size() > kMaxBreadcrumbPointsPerFirefighter
                    ? (ff.breadcrumb_history.size() - kMaxBreadcrumbPointsPerFirefighter)
                    : 0U;
            for (std::size_t i = start_idx; i < ff.breadcrumb_history.size(); ++i) {
                q.push_back(ff.breadcrumb_history[i].position);
            }
        }
        if (q.empty() || !(q.back() == ff.position)) {
            q.push_back(ff.position);
        }
        while (q.size() > kMaxBreadcrumbPointsPerFirefighter) {
            q.pop_front();
        }
    }
    return core::Status::success();
}

std::size_t FirefighterRenderer::cached_breadcrumb_length(
    std::uint64_t firefighter_id) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = breadcrumb_trails_.find(firefighter_id);
    return it == breadcrumb_trails_.end() ? 0U : it->second.size();
}

FirefighterRenderFrame FirefighterRenderer::build_firefighter_visuals(
    const time::Timestamp& now,
    double anim_phase) const {
    std::lock_guard<std::mutex> lock(mutex_);
    FirefighterRenderFrame out;
    out.generated_at = now;
    out.anim_phase = std::clamp(anim_phase, 0.0, 1.0);
    out.active_floor_filter = floor_filter_;
    out.active_squad_filter = squad_filter_;

    if (!latest_snapshot_.has_value()) {
        return out;
    }

    out.snapshot_sequence = latest_snapshot_->snapshot_sequence;
    const float pulse = 0.5f + 0.5f * static_cast<float>(std::sin(out.anim_phase * 6.2831853));

    for (const auto& ff : latest_snapshot_->firefighters) {
        const std::uint64_t ff_id = ff.firefighter_id.value();
        const std::uint64_t fid = ff.floor_id.value();
        if (floor_filter_.has_value() && fid != *floor_filter_) {
            continue;
        }
        if (!squad_filter_.empty() && ff.squad_id != squad_filter_) {
            continue;
        }

        const FirefighterAlertTier tier = evaluate_tier(ff);
        const ColorRgba badge_col = badge_color_for(tier, pulse);
        const ColorRgba scba_col = scba_color_for(ff.air_tank.remaining_percent,
                                                  ff.air_tank.low_air_alarm,
                                                  ff.air_tank.vibralert_critical);

        FirefighterVisualState vis;
        vis.firefighter_id = ff_id;
        vis.callsign = ff.callsign;
        vis.squad_id = ff.squad_id;
        vis.floor_id = fid;
        vis.zone_id = ff.zone_id.value();
        vis.room_id = ff.room_id.value();
        vis.position = ff.position;
        vis.heart_rate_bpm = ff.heart_rate_bpm;
        vis.respiratory_rate_rpm = ff.respiratory_rate_rpm;
        vis.scba_remaining_percent = ff.air_tank.remaining_percent;
        vis.scba_minutes_remaining = ff.air_tank.estimated_minutes_remaining;
        vis.core_body_temp_c = ff.thermal.core_body_temp_c;
        vis.suit_outer_temp_k = ff.thermal.suit_outer_temp_k;
        vis.ppe_integrity_percent = ff.equipment.ppe_integrity_percent;
        vis.safety_score = ff.safety_score;
        vis.exit_eta_s = ff.predicted_exit_eta_s;
        vis.health = ff.health;
        vis.thermal_zone = ff.thermal.exposure_zone;
        vis.comms_status = ff.comms.comms_status;
        vis.mission_status = ff.mission.status;
        vis.low_air_alarm = ff.air_tank.low_air_alarm;
        vis.vibralert_critical = ff.air_tank.vibralert_critical;
        vis.pass_alarm_active = ff.equipment.pass_alarm_active;
        vis.mayday_active = ff.comms.mayday_active;
        vis.recall_recommended = ff.recall_recommended;
        vis.needs_rescue_rit = ff.needs_rescue_rit;
        vis.simulated = ff.simulated;
        vis.alert_tier = tier;
        vis.epistemic = ff.simulated
                            ? EpistemicVisualStatus::Simulated
                            : (ff.comms.comms_status == sensors::FirefighterCommsStatus::LostSignal
                                   ? EpistemicVisualStatus::Stale
                                   : EpistemicVisualStatus::Known);
        vis.badge_color = badge_col;
        vis.scba_bar_color = scba_col;

        ++out.total_rendered_firefighters;
        if (tier == FirefighterAlertTier::Warning) {
            ++out.warning_count;
        } else if (tier == FirefighterAlertTier::Critical) {
            ++out.critical_mayday_rit_count;
        }
        if (ff.air_tank.low_air_alarm || ff.air_tank.vibralert_critical) {
            ++out.low_air_count;
        }
        out.min_air_minutes_remaining =
            std::min(out.min_air_minutes_remaining, ff.air_tank.estimated_minutes_remaining);

        // Responder badge mesh
        out.badge_meshes.push_back(MeshBuilder::build_box(
            {ff.position.x - 0.38, ff.position.y - 0.38, ff.position.z},
            {ff.position.x + 0.38, ff.position.y + 0.38, ff.position.z + 1.90}, badge_col, ff_id));

        // SCBA air bar gauge mesh floating above responder shoulder height
        const double scba_frac = std::clamp(ff.air_tank.remaining_percent / 100.0, 0.05, 1.0);
        const double bar_w = 0.90 * scba_frac;
        out.scba_bar_meshes.push_back(MeshBuilder::build_box(
            {ff.position.x - 0.45, ff.position.y - 0.08, ff.position.z + 2.02},
            {ff.position.x - 0.45 + bar_w, ff.position.y + 0.08, ff.position.z + 2.16}, scba_col,
            ff_id));

        // Alert halo mesh for warning or critical state
        if (tier != FirefighterAlertTier::Nominal) {
            const double rad =
                (tier == FirefighterAlertTier::Critical) ? (0.75 + 0.35 * pulse) : 0.65;
            ColorRgba hcol =
                (tier == FirefighterAlertTier::Critical) ? palette::kDanger : palette::kWarning;
            hcol.a = (tier == FirefighterAlertTier::Critical) ? (0.55f + 0.40f * pulse) : 0.65f;
            out.alert_halo_meshes.push_back(MeshBuilder::build_box(
                {ff.position.x - rad, ff.position.y - rad, ff.position.z + 0.03},
                {ff.position.x + rad, ff.position.y + rad, ff.position.z + 0.25}, hcol, ff_id));
        }

        // Breadcrumb lines
        const auto trail_it = breadcrumb_trails_.find(ff_id);
        if (trail_it != breadcrumb_trails_.end() && trail_it->second.size() >= 2U) {
            ColorRgba bcol = badge_col;
            bcol.a = 0.65f;
            for (std::size_t i = 1U; i < trail_it->second.size(); ++i) {
                out.breadcrumb_lines.push_back(
                    {trail_it->second[i - 1U], trail_it->second[i], bcol, ff_id,
                     layer_bit(TwinLayer::Firefighters)});
            }
        }

        // Mission target vector
        if (ff.mission.target_room_id.value() != 0U) {
            if (const auto tit = room_targets_.find(ff.mission.target_room_id.value());
                tit != room_targets_.end()) {
                out.mission_lines.push_back(
                    {ff.position, tit->second, palette::kSelectedCyan, ff_id,
                     layer_bit(TwinLayer::Firefighters)});
            }
        }

        // HUD label
        TwinLabelItem lbl;
        lbl.node_id = ff_id;
        lbl.floor_id = fid;
        lbl.world_position = {ff.position.x, ff.position.y, ff.position.z + 2.35};
        lbl.text = format_hud_label(ff, tier);
        lbl.epistemic = vis.epistemic;
        lbl.color = badge_col;
        out.labels.push_back(std::move(lbl));

        out.firefighters.push_back(std::move(vis));
    }

    return out;
}

} // namespace firevision::digital_twin
