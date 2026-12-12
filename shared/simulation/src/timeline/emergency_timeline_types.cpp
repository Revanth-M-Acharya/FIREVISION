#include "firevision/simulation/timeline/emergency_timeline_types.hpp"

#include <cmath>

namespace firevision::simulation {

namespace {

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& item : src) {
        dst.push_back(item);
    }
}

[[nodiscard]] bool approx_eq(double a, double b) noexcept {
    if (std::isnan(a) || std::isnan(b)) {
        return false;
    }
    return std::fabs(a - b) <= 1e-9;
}

} // namespace

bool IncidentTimelineMilestoneState::operator==(
    const IncidentTimelineMilestoneState& other) const noexcept {
    return event_id == other.event_id &&
           approx_eq(offset_s, other.offset_s) &&
           event_kind == other.event_kind &&
           title == other.title &&
           target_room_id == other.target_room_id &&
           approx_eq(severity, other.severity) &&
           triggered == other.triggered &&
           approx_eq(triggered_at_s, other.triggered_at_s);
}

TimelineTickFrame::TimelineTickFrame(const TimelineTickFrame& other)
    : tick_index(other.tick_index),
      elapsed_s(other.elapsed_s),
      simulation_time(other.simulation_time),
      environment_tag(other.environment_tag),
      world_effects(other.world_effects),
      fire_metrics(other.fire_metrics),
      human_metrics(other.human_metrics),
      sensor_stats(other.sensor_stats),
      outcome(other.outcome) {
    copy_vec(emitted_sensor_frames, other.emitted_sensor_frames);
    copy_vec(newly_triggered_milestones, other.newly_triggered_milestones);
}

TimelineTickFrame& TimelineTickFrame::operator=(const TimelineTickFrame& other) {
    if (this == &other) {
        return *this;
    }
    tick_index = other.tick_index;
    elapsed_s = other.elapsed_s;
    simulation_time = other.simulation_time;
    environment_tag = other.environment_tag;
    world_effects = other.world_effects;
    fire_metrics = other.fire_metrics;
    human_metrics = other.human_metrics;
    sensor_stats = other.sensor_stats;
    outcome = other.outcome;
    copy_vec(emitted_sensor_frames, other.emitted_sensor_frames);
    copy_vec(newly_triggered_milestones, other.newly_triggered_milestones);
    return *this;
}

SimulationWorldUpdatePacket::SimulationWorldUpdatePacket(
    const SimulationWorldUpdatePacket& other)
    : scenario_id(other.scenario_id),
      building_id(other.building_id),
      tick_index(other.tick_index),
      elapsed_s(other.elapsed_s),
      simulation_time(other.simulation_time),
      environment_tag(other.environment_tag),
      facility(other.facility) {
    copy_vec(fire_rooms, other.fire_rooms);
    copy_vec(human_agents, other.human_agents);
    copy_vec(sensor_frames, other.sensor_frames);
}

SimulationWorldUpdatePacket& SimulationWorldUpdatePacket::operator=(
    const SimulationWorldUpdatePacket& other) {
    if (this == &other) {
        return *this;
    }
    scenario_id = other.scenario_id;
    building_id = other.building_id;
    tick_index = other.tick_index;
    elapsed_s = other.elapsed_s;
    simulation_time = other.simulation_time;
    environment_tag = other.environment_tag;
    facility = other.facility;
    copy_vec(fire_rooms, other.fire_rooms);
    copy_vec(human_agents, other.human_agents);
    copy_vec(sensor_frames, other.sensor_frames);
    return *this;
}

IncidentTimelineTrace::IncidentTimelineTrace(const IncidentTimelineTrace& other)
    : version(other.version),
      environment_tag(other.environment_tag),
      scenario_id(other.scenario_id),
      scenario_name(other.scenario_name),
      total_elapsed_s(other.total_elapsed_s),
      total_ticks(other.total_ticks),
      final_status(other.final_status),
      final_scenario_score(other.final_scenario_score),
      final_fire_metrics(other.final_fire_metrics),
      final_human_metrics(other.final_human_metrics) {
    copy_vec(milestones, other.milestones);
    copy_vec(checkpoints, other.checkpoints);
}

IncidentTimelineTrace& IncidentTimelineTrace::operator=(const IncidentTimelineTrace& other) {
    if (this == &other) {
        return *this;
    }
    version = other.version;
    environment_tag = other.environment_tag;
    scenario_id = other.scenario_id;
    scenario_name = other.scenario_name;
    total_elapsed_s = other.total_elapsed_s;
    total_ticks = other.total_ticks;
    final_status = other.final_status;
    final_scenario_score = other.final_scenario_score;
    final_fire_metrics = other.final_fire_metrics;
    final_human_metrics = other.final_human_metrics;
    copy_vec(milestones, other.milestones);
    copy_vec(checkpoints, other.checkpoints);
    return *this;
}

bool IncidentTimelineTrace::operator==(const IncidentTimelineTrace& other) const noexcept {
    return version.major == other.version.major &&
           version.minor == other.version.minor &&
           version.patch == other.version.patch &&
           environment_tag == other.environment_tag &&
           scenario_id == other.scenario_id &&
           scenario_name == other.scenario_name &&
           approx_eq(total_elapsed_s, other.total_elapsed_s) &&
           total_ticks == other.total_ticks &&
           final_status == other.final_status &&
           approx_eq(final_scenario_score, other.final_scenario_score) &&
           milestones == other.milestones &&
           checkpoints.size() == other.checkpoints.size();
}

} // namespace firevision::simulation
