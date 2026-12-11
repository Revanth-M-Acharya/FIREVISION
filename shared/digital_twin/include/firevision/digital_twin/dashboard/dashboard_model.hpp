#ifndef FIREVISION_DIGITAL_TWIN_DASHBOARD_DASHBOARD_MODEL_HPP
#define FIREVISION_DIGITAL_TWIN_DASHBOARD_DASHBOARD_MODEL_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"
#include "firevision/digital_twin/digital_twin_types.hpp"
#include "firevision/digital_twin/rendering/render_snapshot.hpp"
#include "firevision/digital_twin/visualizers/sensor_visualizer.hpp"
#include "firevision/sensors/ai_decision_types.hpp"
#include "firevision/sensors/ai_risk_types.hpp"
#include "firevision/sensors/fire_prediction_types.hpp"
#include "firevision/sensors/firefighter_twin_types.hpp"
#include "firevision/sensors/hazard_engine_types.hpp"
#include "firevision/sensors/occupancy_types.hpp"
#include "firevision/serialization/serialization.hpp"
#include "firevision/time/time.hpp"

namespace firevision::digital_twin {

enum class DashboardPage : std::uint8_t {
    CommandCenter = 0U,
    BlackBox = 1U,
    Guide = 2U
};

[[nodiscard]] constexpr const char* to_string(DashboardPage p) noexcept {
    switch (p) {
        case DashboardPage::CommandCenter: return "CommandCenter";
        case DashboardPage::BlackBox: return "BlackBox";
        case DashboardPage::Guide: return "Guide";
    }
    return "CommandCenter";
}

enum class DashboardTheme : std::uint8_t {
    Dark = 0U,
    Light = 1U
};

[[nodiscard]] constexpr const char* to_string(DashboardTheme t) noexcept {
    switch (t) {
        case DashboardTheme::Dark: return "Dark";
        case DashboardTheme::Light: return "Light";
    }
    return "Dark";
}

enum class DashboardPanelId : std::uint8_t {
    BuildingOverview = 0U,
    FloorSelector = 1U,
    LiveMap = 2U,
    SensorStatus = 3U,
    FirePrediction = 4U,
    Occupancy = 5U,
    FirefighterStatus = 6U,
    MissionStatus = 7U,
    IncidentTimeline = 8U,
    Alerts = 9U,
    SystemHealth = 10U,
    ResourceAllocation = 11U,
    Weather = 12U,
    Communications = 13U,
    AiRecommendations = 14U,
    MissionQueue = 15U,
    StatisticsKpis = 16U
};

inline constexpr std::size_t kDashboardPanelCount = 17U;

[[nodiscard]] constexpr const char* to_string(DashboardPanelId id) noexcept {
    switch (id) {
        case DashboardPanelId::BuildingOverview: return "BuildingOverview";
        case DashboardPanelId::FloorSelector: return "FloorSelector";
        case DashboardPanelId::LiveMap: return "LiveMap";
        case DashboardPanelId::SensorStatus: return "SensorStatus";
        case DashboardPanelId::FirePrediction: return "FirePrediction";
        case DashboardPanelId::Occupancy: return "Occupancy";
        case DashboardPanelId::FirefighterStatus: return "FirefighterStatus";
        case DashboardPanelId::MissionStatus: return "MissionStatus";
        case DashboardPanelId::IncidentTimeline: return "IncidentTimeline";
        case DashboardPanelId::Alerts: return "Alerts";
        case DashboardPanelId::SystemHealth: return "SystemHealth";
        case DashboardPanelId::ResourceAllocation: return "ResourceAllocation";
        case DashboardPanelId::Weather: return "Weather";
        case DashboardPanelId::Communications: return "Communications";
        case DashboardPanelId::AiRecommendations: return "AiRecommendations";
        case DashboardPanelId::MissionQueue: return "MissionQueue";
        case DashboardPanelId::StatisticsKpis: return "StatisticsKpis";
    }
    return "BuildingOverview";
}

struct DashboardThemePalette {
    DashboardTheme theme{DashboardTheme::Dark};
    ColorRgba background{palette::kBackground};
    ColorRgba panel{palette::kPanel};
    ColorRgba secondary{palette::kSecondary};
    ColorRgba primary{palette::kPrimary};
    ColorRgba danger{palette::kDanger};
    ColorRgba warning{palette::kWarning};
    ColorRgba success{palette::kSuccess};
    ColorRgba text{palette::kText};
    ColorRgba muted{palette::kMuted};
    ColorRgba unknown_stale{palette::kUnknownStale};
};

[[nodiscard]] constexpr DashboardThemePalette theme_palette_for(DashboardTheme t) noexcept {
    if (t == DashboardTheme::Light) {
        return DashboardThemePalette{
            DashboardTheme::Light,
            ColorRgba{0.961f, 0.969f, 0.980f, 1.0f}, // #F5F7FA
            ColorRgba{1.000f, 1.000f, 1.000f, 1.0f}, // #FFFFFF
            ColorRgba{0.910f, 0.929f, 0.953f, 1.0f}, // #E8EDF3
            palette::kPrimary,
            palette::kDanger,
            palette::kWarning,
            palette::kSuccess,
            ColorRgba{0.078f, 0.102f, 0.133f, 1.0f}, // #141A22
            ColorRgba{0.349f, 0.396f, 0.455f, 1.0f}, // #596574
            palette::kUnknownStale};
    }
    return DashboardThemePalette{};
}

enum class DockSlot : std::uint8_t {
    Center = 0U,
    Left = 1U,
    Right = 2U,
    Bottom = 3U,
    Floating = 4U
};

struct DockPanelLayout {
    DashboardPanelId panel_id{DashboardPanelId::BuildingOverview};
    DockSlot slot{DockSlot::Center};
    std::uint32_t tab_order{0U};
    double width_ratio{0.25};
    double height_ratio{0.35};
    bool visible{true};
    bool docked{true};
};

struct DashboardFilter {
    std::string search_query{};
    std::optional<std::uint64_t> floor_id{};
    std::optional<sensors::IncidentSeverityClass> min_severity{};
    std::optional<sensors::TrackedPersonRole> role_filter{};
    bool active_alerts_only{false};
};

struct DashboardBookmark {
    std::uint64_t bookmark_id{0U};
    std::string label{};
    DashboardPage page{DashboardPage::CommandCenter};
    std::optional<std::uint64_t> floor_id{};
    std::optional<std::uint64_t> focus_entity_id{};
    std::uint64_t timeline_ns{0U};
};

struct PanelSummaryCard {
    DashboardPanelId panel_id{DashboardPanelId::BuildingOverview};
    std::string title{};
    std::string status_badge{"OK"};
    std::string summary{};
    std::size_t item_count{0U};
    bool highlighted{false};
    bool degraded{false};
};

struct AlertBannerVm {
    std::uint64_t alert_id{0U};
    std::string source{};
    sensors::ThreatLevel severity{sensors::ThreatLevel::Moderate};
    std::uint64_t floor_id{0U};
    std::string message{};
};

struct TimelineEntryVm {
    std::uint64_t event_id{0U};
    time::Timestamp timestamp{};
    std::string category{};
    std::string description{};
};

struct SystemHealthVm {
    std::size_t services_online{5U};
    std::size_t services_total{5U};
    double cpu_load_percent{18.0};
    double memory_mb{64.0};
    bool sync_degraded{false};
    std::string watchdog_status{"HEALTHY"};
};

struct WeatherVm {
    double ambient_temp_c{22.0};
    double wind_speed_mps{2.5};
    double wind_heading_deg{90.0};
    double relative_humidity_pct{45.0};
    std::string condition{"Clear"};
};

struct OperatorCommandIntent {
    std::uint64_t intent_id{0U};
    std::string operator_id{};
    std::string action_kind{};
    std::uint64_t target_id{0U};
    std::string reason{};
    bool operator_confirmed{false};
};

struct OperatorCommandReceipt {
    bool accepted{false};
    bool blocked_read_only{false};
    bool executed_autonomously{false};
    std::uint64_t intent_id{0U};
    std::string message{};
};

struct DashboardStateInputs {
    std::optional<RenderSnapshot> render_snapshot{};
    std::optional<SensorVisualizationFrame> sensor_frame{};
    std::optional<sensors::FirePredictionResult> fire_prediction{};
    std::optional<sensors::OccupancyIntelligenceSnapshot> occupancy{};
    std::optional<sensors::BuildingHazardSnapshot> hazards{};
    std::optional<sensors::BuildingRiskAssessment> risk{};
    std::optional<sensors::SquadDigitalTwinSnapshot> squad{};
    std::optional<sensors::BuildingDecisionPlan> decision_plan{};
    SystemHealthVm system_health{};
    WeatherVm weather{};
    std::vector<TimelineEntryVm> timeline_events{};
    bool simulated_data{false};
};

struct DashboardSnapshot final : public serialization::Serializable {
    time::Timestamp generated_at{};
    std::uint64_t snapshot_sequence{0U};
    DashboardPage active_page{DashboardPage::CommandCenter};
    DashboardTheme active_theme{DashboardTheme::Dark};
    DashboardThemePalette palette{};
    bool replay_read_only{false};
    bool simulated_mode{false};
    std::optional<DashboardPanelId> fullscreen_panel{};
    DashboardFilter filter{};

    std::uint64_t building_id{0U};
    std::uint64_t bsm_version{0U};
    sensors::ThreatLevel overall_threat{sensors::ThreatLevel::None};
    std::size_t total_sensors{0U};
    std::size_t active_alarms{0U};
    std::size_t total_occupants{0U};
    std::size_t vulnerable_occupants{0U};
    std::size_t trapped_occupants{0U};
    std::size_t active_firefighters{0U};
    std::size_t mayday_or_rit_count{0U};
    std::size_t unsafe_rooms{0U};
    std::size_t active_missions{0U};
    std::size_t ai_recommendations_count{0U};

    SystemHealthVm system_health{};
    WeatherVm weather{};
    std::vector<PanelSummaryCard> panels{};
    std::vector<DockPanelLayout> dock_layout{};
    std::vector<AlertBannerVm> alerts{};
    std::vector<TimelineEntryVm> timeline{};
    std::vector<DashboardBookmark> bookmarks{};

    DashboardSnapshot() = default;
    DashboardSnapshot(const DashboardSnapshot& other);
    DashboardSnapshot(DashboardSnapshot&& other) noexcept = default;
    DashboardSnapshot& operator=(const DashboardSnapshot& other);
    DashboardSnapshot& operator=(DashboardSnapshot&& other) noexcept = default;
    ~DashboardSnapshot() override = default;

    [[nodiscard]] serialization::ContractVersion schema_version() const noexcept override {
        return kDigitalTwinSceneVersion;
    }

    [[nodiscard]] const PanelSummaryCard* find_panel(DashboardPanelId id) const noexcept;
    [[nodiscard]] std::vector<PanelSummaryCard> matching_panels() const;
};

// Command Center / Black Box / Guide UI Read-Model & Layout State Manager (Phase 4.8).
class DashboardModel final {
public:
    explicit DashboardModel(std::string model_id = "dt-dashboard-model");
    ~DashboardModel() = default;

    DashboardModel(const DashboardModel&) = delete;
    DashboardModel& operator=(const DashboardModel&) = delete;

    void update_from_state(const DashboardStateInputs& inputs,
                           const time::Timestamp& now);

    void set_page(DashboardPage page);
    void set_replay_mode(bool replay_active);
    void set_theme(DashboardTheme theme);
    void set_fullscreen_panel(std::optional<DashboardPanelId> panel_id);
    void dock_panel(DashboardPanelId panel_id,
                    DockSlot slot,
                    std::uint32_t tab_order = 0U,
                    double width_ratio = 0.25,
                    double height_ratio = 0.35);
    void set_panel_visibility(DashboardPanelId panel_id, bool visible);
    void set_search_filter(DashboardFilter filter);
    void add_bookmark(DashboardBookmark bookmark);
    bool remove_bookmark(std::uint64_t bookmark_id);

    [[nodiscard]] OperatorCommandReceipt request_operator_command(
        const OperatorCommandIntent& intent) const;

    [[nodiscard]] DashboardSnapshot snapshot() const;
    [[nodiscard]] DashboardPage active_page() const noexcept;
    [[nodiscard]] bool is_read_only() const noexcept;

private:
    void init_default_layout_locked();

    std::string id_;
    mutable std::mutex mutex_{};
    DashboardPage active_page_{DashboardPage::CommandCenter};
    DashboardTheme active_theme_{DashboardTheme::Dark};
    bool replay_active_{false};
    std::optional<DashboardPanelId> fullscreen_panel_{};
    DashboardFilter filter_{};
    std::map<DashboardPanelId, DockPanelLayout> dock_map_{};
    std::vector<DashboardBookmark> bookmarks_{};
    DashboardStateInputs last_inputs_{};
    time::Timestamp last_updated_at_{};
    std::uint64_t next_seq_{1U};
};

} // namespace firevision::digital_twin

#endif // FIREVISION_DIGITAL_TWIN_DASHBOARD_DASHBOARD_MODEL_HPP
