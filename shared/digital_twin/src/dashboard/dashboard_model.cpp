#include "firevision/digital_twin/dashboard/dashboard_model.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <utility>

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

std::string to_lower_ascii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

bool contains_case_insensitive(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) {
        return true;
    }
    return to_lower_ascii(haystack).find(to_lower_ascii(needle)) != std::string::npos;
}

} // namespace

DashboardSnapshot::DashboardSnapshot(const DashboardSnapshot& other)
    : generated_at(other.generated_at),
      snapshot_sequence(other.snapshot_sequence),
      active_page(other.active_page),
      active_theme(other.active_theme),
      palette(other.palette),
      replay_read_only(other.replay_read_only),
      simulated_mode(other.simulated_mode),
      fullscreen_panel(other.fullscreen_panel),
      filter(other.filter),
      building_id(other.building_id),
      bsm_version(other.bsm_version),
      overall_threat(other.overall_threat),
      total_sensors(other.total_sensors),
      active_alarms(other.active_alarms),
      total_occupants(other.total_occupants),
      vulnerable_occupants(other.vulnerable_occupants),
      trapped_occupants(other.trapped_occupants),
      active_firefighters(other.active_firefighters),
      mayday_or_rit_count(other.mayday_or_rit_count),
      unsafe_rooms(other.unsafe_rooms),
      active_missions(other.active_missions),
      ai_recommendations_count(other.ai_recommendations_count),
      system_health(other.system_health),
      weather(other.weather) {
    copy_vec(panels, other.panels);
    copy_vec(dock_layout, other.dock_layout);
    copy_vec(alerts, other.alerts);
    copy_vec(timeline, other.timeline);
    copy_vec(bookmarks, other.bookmarks);
}

DashboardSnapshot& DashboardSnapshot::operator=(const DashboardSnapshot& other) {
    if (this == &other) {
        return *this;
    }
    generated_at = other.generated_at;
    snapshot_sequence = other.snapshot_sequence;
    active_page = other.active_page;
    active_theme = other.active_theme;
    palette = other.palette;
    replay_read_only = other.replay_read_only;
    simulated_mode = other.simulated_mode;
    fullscreen_panel = other.fullscreen_panel;
    filter = other.filter;
    building_id = other.building_id;
    bsm_version = other.bsm_version;
    overall_threat = other.overall_threat;
    total_sensors = other.total_sensors;
    active_alarms = other.active_alarms;
    total_occupants = other.total_occupants;
    vulnerable_occupants = other.vulnerable_occupants;
    trapped_occupants = other.trapped_occupants;
    active_firefighters = other.active_firefighters;
    mayday_or_rit_count = other.mayday_or_rit_count;
    unsafe_rooms = other.unsafe_rooms;
    active_missions = other.active_missions;
    ai_recommendations_count = other.ai_recommendations_count;
    system_health = other.system_health;
    weather = other.weather;
    copy_vec(panels, other.panels);
    copy_vec(dock_layout, other.dock_layout);
    copy_vec(alerts, other.alerts);
    copy_vec(timeline, other.timeline);
    copy_vec(bookmarks, other.bookmarks);
    return *this;
}

const PanelSummaryCard* DashboardSnapshot::find_panel(DashboardPanelId id) const noexcept {
    for (const auto& p : panels) {
        if (p.panel_id == id) {
            return &p;
        }
    }
    return nullptr;
}

std::vector<PanelSummaryCard> DashboardSnapshot::matching_panels() const {
    std::vector<PanelSummaryCard> out;
    for (const auto& p : panels) {
        if (contains_case_insensitive(p.title, filter.search_query) ||
            contains_case_insensitive(p.summary, filter.search_query) ||
            contains_case_insensitive(p.status_badge, filter.search_query)) {
            out.push_back(p);
        }
    }
    return out;
}

DashboardModel::DashboardModel(std::string model_id)
    : id_(model_id.empty() ? "dt-dashboard-model" : std::move(model_id)) {
    std::lock_guard<std::mutex> lock(mutex_);
    init_default_layout_locked();
}

void DashboardModel::init_default_layout_locked() {
    for (std::size_t i = 0U; i < kDashboardPanelCount; ++i) {
        const auto pid = static_cast<DashboardPanelId>(i);
        DockPanelLayout d;
        d.panel_id = pid;
        d.tab_order = static_cast<std::uint32_t>(i);
        if (pid == DashboardPanelId::LiveMap || pid == DashboardPanelId::BuildingOverview) {
            d.slot = DockSlot::Center;
        } else if (pid == DashboardPanelId::FloorSelector || pid == DashboardPanelId::SensorStatus ||
                   pid == DashboardPanelId::Occupancy) {
            d.slot = DockSlot::Left;
        } else if (pid == DashboardPanelId::Alerts || pid == DashboardPanelId::IncidentTimeline ||
                   pid == DashboardPanelId::SystemHealth) {
            d.slot = DockSlot::Bottom;
        } else {
            d.slot = DockSlot::Right;
        }
        dock_map_[pid] = d;
    }
}

void DashboardModel::update_from_state(const DashboardStateInputs& inputs,
                                       const time::Timestamp& now) {
    std::lock_guard<std::mutex> lock(mutex_);
    last_inputs_ = inputs;
    last_updated_at_ = now;
    ++next_seq_;
}

void DashboardModel::set_page(DashboardPage page) {
    std::lock_guard<std::mutex> lock(mutex_);
    active_page_ = page;
}

void DashboardModel::set_replay_mode(bool replay_active) {
    std::lock_guard<std::mutex> lock(mutex_);
    replay_active_ = replay_active;
}

void DashboardModel::set_theme(DashboardTheme theme) {
    std::lock_guard<std::mutex> lock(mutex_);
    active_theme_ = theme;
}

void DashboardModel::set_fullscreen_panel(std::optional<DashboardPanelId> panel_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    fullscreen_panel_ = panel_id;
}

void DashboardModel::dock_panel(DashboardPanelId panel_id,
                                DockSlot slot,
                                std::uint32_t tab_order,
                                double width_ratio,
                                double height_ratio) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& d = dock_map_[panel_id];
    d.panel_id = panel_id;
    d.slot = slot;
    d.tab_order = tab_order;
    d.width_ratio = std::clamp(width_ratio, 0.05, 1.0);
    d.height_ratio = std::clamp(height_ratio, 0.05, 1.0);
    d.docked = (slot != DockSlot::Floating);
}

void DashboardModel::set_panel_visibility(DashboardPanelId panel_id, bool visible) {
    std::lock_guard<std::mutex> lock(mutex_);
    dock_map_[panel_id].visible = visible;
}

void DashboardModel::set_search_filter(DashboardFilter filter) {
    std::lock_guard<std::mutex> lock(mutex_);
    filter_ = std::move(filter);
}

void DashboardModel::add_bookmark(DashboardBookmark bookmark) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (bookmark.bookmark_id == 0U) {
        bookmark.bookmark_id = bookmarks_.size() + 1U;
    }
    bookmarks_.push_back(std::move(bookmark));
}

bool DashboardModel::remove_bookmark(std::uint64_t bookmark_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto old_sz = bookmarks_.size();
    bookmarks_.erase(
        std::remove_if(bookmarks_.begin(), bookmarks_.end(),
                       [bookmark_id](const DashboardBookmark& b) {
                           return b.bookmark_id == bookmark_id;
                       }),
        bookmarks_.end());
    return bookmarks_.size() != old_sz;
}

DashboardPage DashboardModel::active_page() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return active_page_;
}

bool DashboardModel::is_read_only() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return replay_active_ || (active_page_ != DashboardPage::CommandCenter);
}

OperatorCommandReceipt DashboardModel::request_operator_command(
    const OperatorCommandIntent& intent) const {
    std::lock_guard<std::mutex> lock(mutex_);
    OperatorCommandReceipt r;
    r.intent_id = intent.intent_id;
    r.executed_autonomously = false;

    if (replay_active_ || active_page_ != DashboardPage::CommandCenter) {
        r.accepted = false;
        r.blocked_read_only = true;
        r.message = "Action blocked: read-only mode (BlackBox replay or Guide page active)";
        return r;
    }
    if (!intent.operator_confirmed) {
        r.accepted = false;
        r.blocked_read_only = false;
        r.message = "Action rejected: explicit operator confirmation required";
        return r;
    }
    if (intent.operator_id.empty() || intent.reason.empty()) {
        r.accepted = false;
        r.blocked_read_only = false;
        r.message = "Action rejected: operator_id and non-empty reason required";
        return r;
    }
    r.accepted = true;
    r.blocked_read_only = false;
    r.message = "Validated operator intent queued for MOC execution";
    return r;
}

DashboardSnapshot DashboardModel::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    DashboardSnapshot out;
    out.generated_at = last_updated_at_;
    out.snapshot_sequence = next_seq_;
    out.active_page = active_page_;
    out.active_theme = active_theme_;
    out.palette = theme_palette_for(active_theme_);
    out.replay_read_only = replay_active_ || (active_page_ != DashboardPage::CommandCenter);
    out.simulated_mode = last_inputs_.simulated_data || (active_page_ == DashboardPage::Guide);
    out.fullscreen_panel = fullscreen_panel_;
    out.filter = filter_;
    out.system_health = last_inputs_.system_health;
    out.weather = last_inputs_.weather;
    copy_vec(out.bookmarks, bookmarks_);
    copy_vec(out.timeline, last_inputs_.timeline_events);

    for (const auto& [pid, dl] : dock_map_) {
        (void)pid;
        out.dock_layout.push_back(dl);
    }

    if (last_inputs_.render_snapshot.has_value()) {
        out.building_id = last_inputs_.render_snapshot->building_id;
        out.bsm_version = last_inputs_.render_snapshot->bsm_version;
        out.system_health.sync_degraded = last_inputs_.render_snapshot->degraded;
    }
    if (last_inputs_.sensor_frame.has_value()) {
        out.total_sensors = last_inputs_.sensor_frame->total_sensors;
        out.active_alarms = last_inputs_.sensor_frame->alarm_count;
    }
    if (last_inputs_.occupancy.has_value()) {
        out.total_occupants = last_inputs_.occupancy->total_active_occupants;
        out.vulnerable_occupants = last_inputs_.occupancy->vulnerable_count;
        out.trapped_occupants = last_inputs_.occupancy->stalled_or_trapped_count;
    }
    if (last_inputs_.squad.has_value()) {
        out.active_firefighters = last_inputs_.squad->total_firefighters;
        out.mayday_or_rit_count = last_inputs_.squad->mayday_or_rit_count;
    }
    if (last_inputs_.hazards.has_value()) {
        out.unsafe_rooms = last_inputs_.hazards->unsafe_room_count;
    }
    if (last_inputs_.risk.has_value()) {
        out.overall_threat = last_inputs_.risk->threat_level;
        out.ai_recommendations_count = last_inputs_.risk->command_suggestions.size();
        for (const auto& cs : last_inputs_.risk->command_suggestions) {
            if (filter_.floor_id.has_value() && cs.floor_id.value() != *filter_.floor_id) {
                continue;
            }
            AlertBannerVm al;
            al.alert_id = cs.suggestion_id;
            al.source = "AI Risk";
            al.severity = last_inputs_.risk->threat_level;
            al.floor_id = cs.floor_id.value();
            al.message = cs.command_text;
            out.alerts.push_back(std::move(al));
        }
    }
    if (last_inputs_.decision_plan.has_value()) {
        out.overall_threat = std::max(out.overall_threat, last_inputs_.decision_plan->overall_threat);
        out.active_missions = last_inputs_.decision_plan->mission_assignments.size();
    }

    auto make_card = [&](DashboardPanelId pid, std::string title, std::string badge,
                         std::string summary, std::size_t items, bool highlighted,
                         bool degraded) {
        PanelSummaryCard c;
        c.panel_id = pid;
        c.title = std::move(title);
        c.status_badge = out.simulated_mode ? ("SIMULATED/" + badge) : std::move(badge);
        c.summary = std::move(summary);
        c.item_count = items;
        c.highlighted = highlighted;
        c.degraded = degraded;
        out.panels.push_back(std::move(c));
    };

    make_card(DashboardPanelId::BuildingOverview, "Building Overview",
              out.system_health.sync_degraded ? "DEGRADED" : "LIVE",
              "BSM v" + std::to_string(out.bsm_version), 1U, false,
              out.system_health.sync_degraded);
    make_card(DashboardPanelId::FloorSelector, "Floor Selector", "SYNC",
              filter_.floor_id.has_value() ? ("Floor #" + std::to_string(*filter_.floor_id))
                                           : "All Floors",
              1U, filter_.floor_id.has_value(), false);
    make_card(DashboardPanelId::LiveMap, "Live 3D/2D Twin Viewport",
              out.replay_read_only ? "READ_ONLY" : "60FPS",
              last_inputs_.render_snapshot.has_value()
                  ? (std::to_string(last_inputs_.render_snapshot->meshes.size()) + " batches")
                  : "No scene",
              last_inputs_.render_snapshot.has_value() ? last_inputs_.render_snapshot->meshes.size() : 0U,
              true, out.system_health.sync_degraded);
    make_card(DashboardPanelId::SensorStatus, "Sensor Network Status",
              out.active_alarms > 0U ? "ALARM" : "NOMINAL",
              std::to_string(out.total_sensors) + " sensors / " +
                  std::to_string(out.active_alarms) + " alarms",
              out.total_sensors, out.active_alarms > 0U, false);
    make_card(DashboardPanelId::FirePrediction, "Fire Behavior Prediction",
              out.unsafe_rooms > 0U ? "ACTIVE" : "CLEAR",
              std::to_string(out.unsafe_rooms) + " unsafe rooms",
              out.unsafe_rooms, out.unsafe_rooms > 0U, false);
    make_card(DashboardPanelId::Occupancy, "Occupancy Intelligence",
              out.trapped_occupants > 0U ? "TRAPPED" : "TRACKING",
              std::to_string(out.total_occupants) + " occupants (" +
                  std::to_string(out.vulnerable_occupants) + " vulnerable)",
              out.total_occupants, out.trapped_occupants > 0U, false);
    make_card(DashboardPanelId::FirefighterStatus, "Firefighter Squad Status",
              out.mayday_or_rit_count > 0U ? "MAYDAY" : "ONLINE",
              std::to_string(out.active_firefighters) + " responders / " +
                  std::to_string(out.mayday_or_rit_count) + " alerts",
              out.active_firefighters, out.mayday_or_rit_count > 0U, false);
    make_card(DashboardPanelId::MissionStatus, "Mission Status", "MONITOR",
              std::to_string(out.active_missions) + " assigned missions",
              out.active_missions, out.active_missions > 0U, false);
    make_card(DashboardPanelId::IncidentTimeline, "Incident Timeline", "LOGGED",
              std::to_string(out.timeline.size()) + " recorded events",
              out.timeline.size(), false, false);
    make_card(DashboardPanelId::Alerts, "Active Alerts",
              !out.alerts.empty() ? "ALERT" : "NONE",
              std::to_string(out.alerts.size()) + " active notices",
              out.alerts.size(), !out.alerts.empty(), false);
    make_card(DashboardPanelId::SystemHealth, "QNX System Health",
              out.system_health.watchdog_status,
              std::to_string(out.system_health.services_online) + "/" +
                  std::to_string(out.system_health.services_total) + " services",
              out.system_health.services_online, false, out.system_health.sync_degraded);

    const std::size_t alloc_count =
        last_inputs_.decision_plan.has_value()
            ? last_inputs_.decision_plan->resource_allocations.size()
            : 0U;
    make_card(DashboardPanelId::ResourceAllocation, "Resource Allocation", "READY",
              std::to_string(alloc_count) + " active allocations", alloc_count, false, false);
    make_card(DashboardPanelId::Weather, "Weather & Ambient Conditions",
              out.weather.condition,
              std::to_string(static_cast<long>(out.weather.ambient_temp_c)) + " C", 1U, false, false);
    make_card(DashboardPanelId::Communications, "Tactical Communications",
              out.mayday_or_rit_count > 0U ? "PRIORITY" : "LINKED",
              "QNX IPC & Radio telemetry", 1U, false, false);
    make_card(DashboardPanelId::AiRecommendations, "AI Command Recommendations",
              out.replay_read_only ? "LOCKED" : "ADVISORY",
              std::to_string(out.ai_recommendations_count) + " recommendations",
              out.ai_recommendations_count, out.ai_recommendations_count > 0U, false);
    make_card(DashboardPanelId::MissionQueue, "Mission Queue",
              out.replay_read_only ? "READ_ONLY" : "QUEUED",
              std::to_string(out.active_missions) + " missions in queue",
              out.active_missions, false, false);
    make_card(DashboardPanelId::StatisticsKpis, "Operational KPIs", "LIVE",
              "Threat=" + std::string(sensors::to_string(out.overall_threat)),
              kDashboardPanelCount, false, false);

    return out;
}

} // namespace firevision::digital_twin
