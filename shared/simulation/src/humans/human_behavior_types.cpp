#include "firevision/simulation/humans/human_behavior_types.hpp"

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

SimulatedFacilityTopology::SimulatedFacilityTopology(const SimulatedFacilityTopology& other)
    : environment_tag(other.environment_tag), rooms(other.rooms) {
    copy_vec(edges, other.edges);
}

SimulatedFacilityTopology& SimulatedFacilityTopology::operator=(
    const SimulatedFacilityTopology& other) {
    if (this == &other) {
        return *this;
    }
    environment_tag = other.environment_tag;
    rooms = other.rooms;
    copy_vec(edges, other.edges);
    return *this;
}

HumanHazardInputs::HumanHazardInputs(const HumanHazardInputs& other)
    : environment_tag(other.environment_tag),
      room_hazards(other.room_hazards),
      door_open_overrides(other.door_open_overrides) {
    copy_vec(collapsed_agent_ids, other.collapsed_agent_ids);
    copy_vec(mayday_firefighter_ids, other.mayday_firefighter_ids);
}

HumanHazardInputs& HumanHazardInputs::operator=(const HumanHazardInputs& other) {
    if (this == &other) {
        return *this;
    }
    environment_tag = other.environment_tag;
    room_hazards = other.room_hazards;
    door_open_overrides = other.door_open_overrides;
    copy_vec(collapsed_agent_ids, other.collapsed_agent_ids);
    copy_vec(mayday_firefighter_ids, other.mayday_firefighter_ids);
    return *this;
}

SimulatedAgentState::SimulatedAgentState(const SimulatedAgentState& other)
    : agent_id(other.agent_id),
      role(other.role),
      responder_mode(other.responder_mode),
      behavior(other.behavior),
      floor_id(other.floor_id),
      room_id(other.room_id),
      target_room_id(other.target_room_id),
      assisting_agent_id(other.assisting_agent_id),
      position(other.position),
      distance_progress_m(other.distance_progress_m),
      speed_mps(other.speed_mps),
      mobility_factor(other.mobility_factor),
      panic_level(other.panic_level),
      health_percent(other.health_percent),
      scba_pressure_bar(other.scba_pressure_bar),
      heart_rate_bpm(other.heart_rate_bpm),
      body_temperature_c(other.body_temperature_c),
      alarm_heard(other.alarm_heard),
      collapsed(other.collapsed),
      evacuated(other.evacuated),
      trapped(other.trapped),
      mayday(other.mayday),
      environment_tag(other.environment_tag) {
    copy_vec(visited_rooms, other.visited_rooms);
}

SimulatedAgentState& SimulatedAgentState::operator=(const SimulatedAgentState& other) {
    if (this == &other) {
        return *this;
    }
    agent_id = other.agent_id;
    role = other.role;
    responder_mode = other.responder_mode;
    behavior = other.behavior;
    floor_id = other.floor_id;
    room_id = other.room_id;
    target_room_id = other.target_room_id;
    assisting_agent_id = other.assisting_agent_id;
    position = other.position;
    distance_progress_m = other.distance_progress_m;
    speed_mps = other.speed_mps;
    mobility_factor = other.mobility_factor;
    panic_level = other.panic_level;
    health_percent = other.health_percent;
    scba_pressure_bar = other.scba_pressure_bar;
    heart_rate_bpm = other.heart_rate_bpm;
    body_temperature_c = other.body_temperature_c;
    alarm_heard = other.alarm_heard;
    collapsed = other.collapsed;
    evacuated = other.evacuated;
    trapped = other.trapped;
    mayday = other.mayday;
    copy_vec(visited_rooms, other.visited_rooms);
    environment_tag = other.environment_tag;
    return *this;
}

bool SimulatedAgentState::operator==(const SimulatedAgentState& other) const noexcept {
    return agent_id == other.agent_id &&
           role == other.role &&
           responder_mode == other.responder_mode &&
           behavior == other.behavior &&
           floor_id == other.floor_id &&
           room_id == other.room_id &&
           target_room_id == other.target_room_id &&
           assisting_agent_id == other.assisting_agent_id &&
           approx_eq(position.x, other.position.x) &&
           approx_eq(position.y, other.position.y) &&
           approx_eq(position.z, other.position.z) &&
           approx_eq(distance_progress_m, other.distance_progress_m) &&
           approx_eq(speed_mps, other.speed_mps) &&
           approx_eq(mobility_factor, other.mobility_factor) &&
           approx_eq(panic_level, other.panic_level) &&
           approx_eq(health_percent, other.health_percent) &&
           approx_eq(scba_pressure_bar, other.scba_pressure_bar) &&
           approx_eq(heart_rate_bpm, other.heart_rate_bpm) &&
           approx_eq(body_temperature_c, other.body_temperature_c) &&
           alarm_heard == other.alarm_heard &&
           collapsed == other.collapsed &&
           evacuated == other.evacuated &&
           trapped == other.trapped &&
           mayday == other.mayday &&
           visited_rooms == other.visited_rooms &&
           environment_tag == other.environment_tag;
}

} // namespace firevision::simulation
