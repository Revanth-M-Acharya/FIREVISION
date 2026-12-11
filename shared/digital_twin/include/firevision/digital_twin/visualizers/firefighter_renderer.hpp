#ifndef FIREVISION_DIGITAL_TWIN_VISUALIZERS_FIREFIGHTER_RENDERER_HPP
#define FIREVISION_DIGITAL_TWIN_VISUALIZERS_FIREFIGHTER_RENDERER_HPP

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/geometry/geometry.hpp"
#include "firevision/sensors/firefighter_twin_types.hpp"
#include "firevision/time/time.hpp"

namespace firevision::digital_twin {

enum class FirefighterAlertTier : std::uint8_t {
    Nominal = 0U,
    Warning = 1U,
    Critical = 2U
};

struct FirefighterVisualState {
    std::uint64_t firefighter_id{0U};
    std::string callsign{};
    std::string squad_id{};
    std::uint64_t floor_id{0U};
    std::uint64_t zone_id{0U};
    std::uint64_t room_id{0U};
    geometry::Point3D position{};

    double heart_rate_bpm{80.0};
    double respiratory_rate_rpm{16.0};
    double scba_remaining_percent{100.0};
    double scba_minutes_remaining{45.0};
    double core_body_temp_c{37.0};
    double suit_outer_temp_k{300.0};
    double ppe_integrity_percent{100.0};
    double safety_score{1.0};
    std::optional<double> exit_eta_s{};

    sensors::FirefighterBiometricHealth health{sensors::FirefighterBiometricHealth::Nominal};
    sensors::ThermalExposureZone thermal_zone{sensors::ThermalExposureZone::Ambient};
    sensors::FirefighterCommsStatus comms_status{sensors::FirefighterCommsStatus::Online};
    sensors::FirefighterMissionStatus mission_status{sensors::FirefighterMissionStatus::Standby};

    bool low_air_alarm{false};
    bool vibralert_critical{false};
    bool pass_alarm_active{false};
    bool mayday_active{false};
    bool recall_recommended{false};
    bool needs_rescue_rit{false};
    bool simulated{false};

    FirefighterAlertTier alert_tier{FirefighterAlertTier::Nominal};
    EpistemicVisualStatus epistemic{EpistemicVisualStatus::Known};
    ColorRgba badge_color{palette::kSelectedCyan};
    ColorRgba scba_bar_color{palette::kSuccess};
};

struct FirefighterRenderFrame {
    time::Timestamp generated_at{};
    std::uint64_t snapshot_sequence{0U};
    double anim_phase{0.0};
    std::optional<std::uint64_t> active_floor_filter{};
    std::string active_squad_filter{};

    std::size_t total_rendered_firefighters{0U};
    std::size_t warning_count{0U};
    std::size_t critical_mayday_rit_count{0U};
    std::size_t low_air_count{0U};
    double min_air_minutes_remaining{100.0};

    std::vector<FirefighterVisualState> firefighters{};
    std::vector<TwinMeshData> badge_meshes{};
    std::vector<TwinMeshData> scba_bar_meshes{};
    std::vector<TwinMeshData> alert_halo_meshes{};
    std::vector<TwinLineSegment> breadcrumb_lines{};
    std::vector<TwinLineSegment> mission_lines{};
    std::vector<TwinLabelItem> labels{};

    FirefighterRenderFrame() = default;
    FirefighterRenderFrame(const FirefighterRenderFrame& other);
    FirefighterRenderFrame(FirefighterRenderFrame&& other) noexcept = default;
    FirefighterRenderFrame& operator=(const FirefighterRenderFrame& other);
    FirefighterRenderFrame& operator=(FirefighterRenderFrame&& other) noexcept = default;
    ~FirefighterRenderFrame() = default;
};

// Firefighter Digital Twin Visualizer: SCBA air, HR/temp vitals, PASS/Mayday/RIT alerts, breadcrumbs,
// thermal exposure, mission vectors & exit ETA overlays (Phase 4.6).
class FirefighterRenderer final : public sensors::IFirefighterTwinSink {
public:
    static constexpr std::size_t kMaxBreadcrumbPointsPerFirefighter = 128U;

    explicit FirefighterRenderer(std::string renderer_id = "dt-firefighter-renderer");
    ~FirefighterRenderer() override = default;

    FirefighterRenderer(const FirefighterRenderer&) = delete;
    FirefighterRenderer& operator=(const FirefighterRenderer&) = delete;

    void set_room_target_position(std::uint64_t room_id, geometry::Point3D target_pos);
    void set_floor_filter(std::optional<std::uint64_t> floor_id);
    void set_squad_filter(std::string squad_id);

    [[nodiscard]] std::string sink_name() const override { return id_; }
    [[nodiscard]] core::Status on_firefighter_twin_updated(
        const sensors::SquadDigitalTwinSnapshot& snapshot) override;

    [[nodiscard]] FirefighterRenderFrame build_firefighter_visuals(
        const time::Timestamp& now,
        double anim_phase = 0.0) const;

    [[nodiscard]] std::size_t cached_breadcrumb_length(std::uint64_t firefighter_id) const noexcept;

private:
    std::string id_;
    mutable std::mutex mutex_{};
    std::map<std::uint64_t, geometry::Point3D> room_targets_{};
    std::optional<sensors::SquadDigitalTwinSnapshot> latest_snapshot_{};
    std::map<std::uint64_t, std::deque<geometry::Point3D>> breadcrumb_trails_{};
    std::optional<std::uint64_t> floor_filter_{};
    std::string squad_filter_{};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_VISUALIZERS_FIREFIGHTER_RENDERER_HPP
