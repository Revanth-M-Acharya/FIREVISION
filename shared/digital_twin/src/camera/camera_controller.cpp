#include "firevision/digital_twin/camera/camera_controller.hpp"

#include <algorithm>
#include <cmath>

namespace firevision::digital_twin {

namespace {

inline constexpr double kDegToRad = 3.14159265358979323846 / 180.0;

bool approx_eq(double a, double b) noexcept { return std::fabs(a - b) <= 1e-6; }

double lerp(double a, double b, double t) noexcept { return a + (b - a) * t; }

geometry::Point3D lerp_pt(geometry::Point3D a, geometry::Point3D b, double t) noexcept {
    return {lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.z, b.z, t)};
}

} // namespace

bool CameraStateSnapshot::operator==(const CameraStateSnapshot& other) const noexcept {
    return mode == other.mode && target == other.target &&
           approx_eq(distance_m, other.distance_m) && approx_eq(yaw_deg, other.yaw_deg) &&
           approx_eq(pitch_deg, other.pitch_deg) && approx_eq(fov_deg, other.fov_deg) &&
           approx_eq(ortho_half_height_m, other.ortho_half_height_m) &&
           approx_eq(aspect_ratio, other.aspect_ratio) &&
           approx_eq(explosion_gap_m, other.explosion_gap_m) &&
           approx_eq(section_height_m, other.section_height_m) &&
           section_active == other.section_active && reduced_motion == other.reduced_motion;
}

void CameraController::set_mode(TwinViewMode mode) {
    std::lock_guard<std::mutex> lock(mutex_);
    desired_.mode = mode;
    switch (mode) {
        case TwinViewMode::TopView:
            desired_.yaw_deg = 0.0;
            desired_.pitch_deg = -89.5;
            desired_.section_active = false;
            desired_.explosion_gap_m = 0.0;
            break;
        case TwinViewMode::Isometric3D:
            desired_.yaw_deg = 45.0;
            desired_.pitch_deg = -35.264;
            desired_.section_active = false;
            desired_.explosion_gap_m = 0.0;
            break;
        case TwinViewMode::Perspective:
        case TwinViewMode::FreeCamera:
        case TwinViewMode::TrackingCamera:
            desired_.section_active = false;
            desired_.explosion_gap_m = 0.0;
            break;
        case TwinViewMode::Orthographic:
            desired_.section_active = false;
            desired_.explosion_gap_m = 0.0;
            break;
        case TwinViewMode::SectionView:
            desired_.yaw_deg = 45.0;
            desired_.pitch_deg = -35.264;
            desired_.section_active = true;
            if (desired_.section_height_m > 1e5) {
                desired_.section_height_m = desired_.target.z + 2.2;
            }
            break;
        case TwinViewMode::ExplosionView:
            desired_.yaw_deg = 45.0;
            desired_.pitch_deg = -35.264;
            desired_.section_active = false;
            if (desired_.explosion_gap_m < 0.5) {
                desired_.explosion_gap_m = 6.0;
            }
            break;
    }
    if (current_.reduced_motion) {
        current_ = desired_;
    }
}

void CameraController::set_viewport_aspect(double aspect_ratio) {
    std::lock_guard<std::mutex> lock(mutex_);
    const double safe = std::clamp(aspect_ratio, 0.25, 4.0);
    current_.aspect_ratio = safe;
    desired_.aspect_ratio = safe;
}

void CameraController::set_reduced_motion(bool reduced) {
    std::lock_guard<std::mutex> lock(mutex_);
    current_.reduced_motion = reduced;
    desired_.reduced_motion = reduced;
    if (reduced) {
        current_ = desired_;
    }
}

void CameraController::set_target(geometry::Point3D target) {
    std::lock_guard<std::mutex> lock(mutex_);
    desired_.target = target;
    if (current_.reduced_motion) {
        current_.target = target;
    }
}

void CameraController::orbit(double delta_yaw_deg, double delta_pitch_deg) {
    std::lock_guard<std::mutex> lock(mutex_);
    desired_.yaw_deg += delta_yaw_deg;
    desired_.pitch_deg = std::clamp(desired_.pitch_deg + delta_pitch_deg, -89.5, 89.0);
    if (current_.reduced_motion) {
        current_.yaw_deg = desired_.yaw_deg;
        current_.pitch_deg = desired_.pitch_deg;
    }
}

void CameraController::pan(double delta_right_m, double delta_up_m) {
    std::lock_guard<std::mutex> lock(mutex_);
    const double yaw = desired_.yaw_deg * kDegToRad;
    const double rx = std::cos(yaw);
    const double ry = std::sin(yaw);
    desired_.target.x += delta_right_m * rx - delta_up_m * ry;
    desired_.target.y += delta_right_m * ry + delta_up_m * rx;
    if (current_.reduced_motion) {
        current_.target = desired_.target;
    }
}

void CameraController::zoom(double factor) {
    std::lock_guard<std::mutex> lock(mutex_);
    const double f = std::clamp(factor, 0.1, 10.0);
    desired_.distance_m = std::clamp(desired_.distance_m * f, 2.0, 1000.0);
    desired_.ortho_half_height_m = std::clamp(desired_.ortho_half_height_m * f, 1.5, 500.0);
    if (current_.reduced_motion) {
        current_.distance_m = desired_.distance_m;
        current_.ortho_half_height_m = desired_.ortho_half_height_m;
    }
}

void CameraController::set_explosion_gap(double gap_m) {
    std::lock_guard<std::mutex> lock(mutex_);
    desired_.explosion_gap_m = std::clamp(gap_m, 0.0, 100.0);
    if (current_.reduced_motion) {
        current_.explosion_gap_m = desired_.explosion_gap_m;
    }
}

void CameraController::set_section_height(double z_clip_m, bool active) {
    std::lock_guard<std::mutex> lock(mutex_);
    desired_.section_height_m = z_clip_m;
    desired_.section_active = active;
    if (current_.reduced_motion) {
        current_.section_height_m = desired_.section_height_m;
        current_.section_active = desired_.section_active;
    }
}

void CameraController::fit_to_bounds(const spatial::BoundingVolume& bounds) {
    if (!bounds.valid) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    desired_.target = bounds.center;
    const double rad = std::max(5.0, bounds.radius);
    desired_.distance_m = rad * 2.2;
    desired_.ortho_half_height_m = rad * 1.15;
    if (current_.reduced_motion) {
        current_ = desired_;
    }
}

void CameraController::step_animation(double dt_seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (current_.reduced_motion || dt_seconds <= 0.0) {
        current_ = desired_;
        return;
    }
    const double t = 1.0 - std::exp(-12.0 * std::min(dt_seconds, 0.25));
    current_.mode = desired_.mode;
    current_.section_active = desired_.section_active;
    current_.target = lerp_pt(current_.target, desired_.target, t);
    current_.distance_m = lerp(current_.distance_m, desired_.distance_m, t);
    current_.yaw_deg = lerp(current_.yaw_deg, desired_.yaw_deg, t);
    current_.pitch_deg = lerp(current_.pitch_deg, desired_.pitch_deg, t);
    current_.fov_deg = lerp(current_.fov_deg, desired_.fov_deg, t);
    current_.ortho_half_height_m =
        lerp(current_.ortho_half_height_m, desired_.ortho_half_height_m, t);
    current_.explosion_gap_m = lerp(current_.explosion_gap_m, desired_.explosion_gap_m, t);
    current_.section_height_m = lerp(current_.section_height_m, desired_.section_height_m, t);
}

CameraStateSnapshot CameraController::state() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_;
}

geometry::Point3D CameraController::compute_eye_for(const CameraStateSnapshot& s) noexcept {
    const double yaw = s.yaw_deg * kDegToRad;
    const double pitch = s.pitch_deg * kDegToRad;
    const double cos_p = std::cos(pitch);
    const double dir_x = cos_p * std::cos(yaw);
    const double dir_y = cos_p * std::sin(yaw);
    const double dir_z = std::sin(pitch);
    return geometry::Point3D{
        s.target.x - dir_x * s.distance_m,
        s.target.y - dir_y * s.distance_m,
        s.target.z - dir_z * s.distance_m};
}

CameraMatrices CameraController::matrices() const {
    std::lock_guard<std::mutex> lock(mutex_);
    CameraMatrices cm;
    cm.eye_position = compute_eye_for(current_);
    const geometry::Vector3D up =
        (std::fabs(current_.pitch_deg) > 85.0) ? geometry::Vector3D{0.0, 1.0, 0.0}
                                               : geometry::Vector3D{0.0, 0.0, 1.0};
    cm.view = Mat4x4::look_at(cm.eye_position, current_.target, up);
    const bool use_ortho = (current_.mode == TwinViewMode::TopView ||
                            current_.mode == TwinViewMode::Orthographic);
    if (use_ortho) {
        const double hh = current_.ortho_half_height_m;
        const double hw = hh * current_.aspect_ratio;
        cm.projection = Mat4x4::orthographic(-hw, hw, -hh, hh, 0.1, 2000.0);
    } else {
        cm.projection = Mat4x4::perspective(
            current_.fov_deg * kDegToRad, current_.aspect_ratio, 0.2, 2000.0);
    }
    cm.view_projection = cm.projection * cm.view;
    (void)cm.view_projection.invert(cm.inverse_view_projection);
    return cm;
}

Ray3D CameraController::screen_ray(double ndc_x, double ndc_y) const {
    const auto cm = matrices();
    const geometry::Point3D p_near = cm.inverse_view_projection.transform_point({ndc_x, ndc_y, -1.0});
    const geometry::Point3D p_far = cm.inverse_view_projection.transform_point({ndc_x, ndc_y, 1.0});
    const double dx = p_far.x - p_near.x;
    const double dy = p_far.y - p_near.y;
    const double dz = p_far.z - p_near.z;
    const double len = std::max(1e-12, std::sqrt(dx * dx + dy * dy + dz * dz));
    return Ray3D{p_near, {dx / len, dy / len, dz / len}};
}

} // namespace firevision::digital_twin
