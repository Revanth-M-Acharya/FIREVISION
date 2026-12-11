#ifndef FIREVISION_DIGITAL_TWIN_CAMERA_CAMERA_CONTROLLER_HPP
#define FIREVISION_DIGITAL_TWIN_CAMERA_CAMERA_CONTROLLER_HPP

#include <mutex>

#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/spatial/spatial_acceleration.hpp"

namespace firevision::digital_twin {

struct CameraMatrices {
    Mat4x4 view{};
    Mat4x4 projection{};
    Mat4x4 view_projection{};
    Mat4x4 inverse_view_projection{};
    geometry::Point3D eye_position{};
};

struct CameraStateSnapshot {
    TwinViewMode mode{TwinViewMode::Isometric3D};
    geometry::Point3D target{0.0, 0.0, 0.0};
    double distance_m{45.0};
    double yaw_deg{45.0};
    double pitch_deg{-35.264};
    double fov_deg{50.0};
    double ortho_half_height_m{24.0};
    double aspect_ratio{16.0 / 9.0};
    double explosion_gap_m{0.0};
    double section_height_m{1e6};
    bool section_active{false};
    bool reduced_motion{false};

    [[nodiscard]] bool operator==(const CameraStateSnapshot& other) const noexcept;
};

class CameraController final {
public:
    CameraController() = default;
    ~CameraController() = default;

    CameraController(const CameraController&) = delete;
    CameraController& operator=(const CameraController&) = delete;

    void set_mode(TwinViewMode mode);
    void set_viewport_aspect(double aspect_ratio);
    void set_reduced_motion(bool reduced);
    void set_target(geometry::Point3D target);
    void orbit(double delta_yaw_deg, double delta_pitch_deg);
    void pan(double delta_right_m, double delta_up_m);
    void zoom(double factor);
    void set_explosion_gap(double gap_m);
    void set_section_height(double z_clip_m, bool active = true);
    void fit_to_bounds(const spatial::BoundingVolume& bounds);

    void step_animation(double dt_seconds);

    [[nodiscard]] CameraStateSnapshot state() const;
    [[nodiscard]] CameraMatrices matrices() const;
    [[nodiscard]] Ray3D screen_ray(double ndc_x, double ndc_y) const;

private:
    static geometry::Point3D compute_eye_for(const CameraStateSnapshot& s) noexcept;

    mutable std::mutex mutex_{};
    CameraStateSnapshot current_{};
    CameraStateSnapshot desired_{};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_CAMERA_CAMERA_CONTROLLER_HPP
