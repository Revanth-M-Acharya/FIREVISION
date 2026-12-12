#include "firevision/simulation/events/event_injection_types.hpp"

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

InjectedEventSpec::InjectedEventSpec(const InjectedEventSpec& other)
    : event_id(other.event_id),
      kind(other.kind),
      priority(other.priority),
      priority_tiebreak(other.priority_tiebreak),
      trigger_time_s(other.trigger_time_s),
      trigger_time_ns(other.trigger_time_ns),
      dependency_mode(other.dependency_mode),
      target_building_id(other.target_building_id),
      target_floor_id(other.target_floor_id),
      target_room_id(other.target_room_id),
      target_door_id(other.target_door_id),
      target_sensor_id(other.target_sensor_id),
      target_camera_id(other.target_camera_id),
      target_zone_id(other.target_zone_id),
      target_occupant_id(other.target_occupant_id),
      target_firefighter_id(other.target_firefighter_id),
      magnitude(other.magnitude),
      duration_s(other.duration_s),
      manual_override_key(other.manual_override_key),
      manual_override_value(other.manual_override_value),
      notes(other.notes),
      environment_tag(other.environment_tag) {
    copy_vec(depends_on_event_ids, other.depends_on_event_ids);
}

InjectedEventSpec& InjectedEventSpec::operator=(const InjectedEventSpec& other) {
    if (this == &other) {
        return *this;
    }
    event_id = other.event_id;
    kind = other.kind;
    priority = other.priority;
    priority_tiebreak = other.priority_tiebreak;
    trigger_time_s = other.trigger_time_s;
    trigger_time_ns = other.trigger_time_ns;
    copy_vec(depends_on_event_ids, other.depends_on_event_ids);
    dependency_mode = other.dependency_mode;
    target_building_id = other.target_building_id;
    target_floor_id = other.target_floor_id;
    target_room_id = other.target_room_id;
    target_door_id = other.target_door_id;
    target_sensor_id = other.target_sensor_id;
    target_camera_id = other.target_camera_id;
    target_zone_id = other.target_zone_id;
    target_occupant_id = other.target_occupant_id;
    target_firefighter_id = other.target_firefighter_id;
    magnitude = other.magnitude;
    duration_s = other.duration_s;
    manual_override_key = other.manual_override_key;
    manual_override_value = other.manual_override_value;
    notes = other.notes;
    environment_tag = other.environment_tag;
    return *this;
}

bool InjectedEventSpec::operator==(const InjectedEventSpec& other) const noexcept {
    return event_id == other.event_id &&
           kind == other.kind &&
           priority == other.priority &&
           priority_tiebreak == other.priority_tiebreak &&
           approx_eq(trigger_time_s, other.trigger_time_s) &&
           trigger_time_ns == other.trigger_time_ns &&
           depends_on_event_ids == other.depends_on_event_ids &&
           dependency_mode == other.dependency_mode &&
           target_building_id == other.target_building_id &&
           target_floor_id == other.target_floor_id &&
           target_room_id == other.target_room_id &&
           target_door_id == other.target_door_id &&
           target_sensor_id == other.target_sensor_id &&
           target_camera_id == other.target_camera_id &&
           target_zone_id == other.target_zone_id &&
           target_occupant_id == other.target_occupant_id &&
           target_firefighter_id == other.target_firefighter_id &&
           approx_eq(magnitude, other.magnitude) &&
           approx_eq(duration_s, other.duration_s) &&
           manual_override_key == other.manual_override_key &&
           manual_override_value == other.manual_override_value &&
           notes == other.notes &&
           environment_tag == other.environment_tag;
}

bool RoomEventEffectState::operator==(const RoomEventEffectState& other) const noexcept {
    return room_id == other.room_id &&
           has_active_fire == other.has_active_fire &&
           approx_eq(fire_intensity_kw, other.fire_intensity_kw) &&
           approx_eq(smoke_density_ratio, other.smoke_density_ratio) &&
           approx_eq(water_depth_m, other.water_depth_m) &&
           approx_eq(gas_ppm, other.gas_ppm) &&
           approx_eq(explosion_damage_ratio, other.explosion_damage_ratio) &&
           flashover_occurred == other.flashover_occurred &&
           power_lost == other.power_lost;
}

bool ManualOverrideRecord::operator==(const ManualOverrideRecord& other) const noexcept {
    return source_event_id == other.source_event_id &&
           approx_eq(applied_time_s, other.applied_time_s) &&
           key == other.key &&
           value == other.value;
}

SimulationWorldEffectsSnapshot::SimulationWorldEffectsSnapshot(
    const SimulationWorldEffectsSnapshot& other)
    : environment_tag(other.environment_tag),
      room_effects(other.room_effects),
      door_open_states(other.door_open_states),
      global_power_failed(other.global_power_failed) {
    copy_vec(power_failed_floors, other.power_failed_floors);
    copy_vec(failed_sensor_ids, other.failed_sensor_ids);
    copy_vec(failed_camera_ids, other.failed_camera_ids);
    copy_vec(comm_loss_zones, other.comm_loss_zones);
    copy_vec(collapsed_occupant_ids, other.collapsed_occupant_ids);
    copy_vec(mayday_firefighter_ids, other.mayday_firefighter_ids);
    copy_vec(pass_alarm_firefighter_ids, other.pass_alarm_firefighter_ids);
    copy_vec(manual_overrides, other.manual_overrides);
}

SimulationWorldEffectsSnapshot& SimulationWorldEffectsSnapshot::operator=(
    const SimulationWorldEffectsSnapshot& other) {
    if (this == &other) {
        return *this;
    }
    environment_tag = other.environment_tag;
    room_effects = other.room_effects;
    door_open_states = other.door_open_states;
    copy_vec(power_failed_floors, other.power_failed_floors);
    global_power_failed = other.global_power_failed;
    copy_vec(failed_sensor_ids, other.failed_sensor_ids);
    copy_vec(failed_camera_ids, other.failed_camera_ids);
    copy_vec(comm_loss_zones, other.comm_loss_zones);
    copy_vec(collapsed_occupant_ids, other.collapsed_occupant_ids);
    copy_vec(mayday_firefighter_ids, other.mayday_firefighter_ids);
    copy_vec(pass_alarm_firefighter_ids, other.pass_alarm_firefighter_ids);
    copy_vec(manual_overrides, other.manual_overrides);
    return *this;
}

bool SimulationWorldEffectsSnapshot::operator==(
    const SimulationWorldEffectsSnapshot& other) const noexcept {
    return environment_tag == other.environment_tag &&
           room_effects == other.room_effects &&
           door_open_states == other.door_open_states &&
           power_failed_floors == other.power_failed_floors &&
           global_power_failed == other.global_power_failed &&
           failed_sensor_ids == other.failed_sensor_ids &&
           failed_camera_ids == other.failed_camera_ids &&
           comm_loss_zones == other.comm_loss_zones &&
           collapsed_occupant_ids == other.collapsed_occupant_ids &&
           mayday_firefighter_ids == other.mayday_firefighter_ids &&
           pass_alarm_firefighter_ids == other.pass_alarm_firefighter_ids &&
           manual_overrides == other.manual_overrides;
}

EventJournalEntry::EventJournalEntry(const EventJournalEntry& other)
    : sequence_number(other.sequence_number),
      event_id(other.event_id),
      kind(other.kind),
      priority(other.priority),
      dispatched_time_s(other.dispatched_time_s),
      dispatched_time_ns(other.dispatched_time_ns),
      rolled_back(other.rolled_back),
      prior_state(other.prior_state) {}

EventJournalEntry& EventJournalEntry::operator=(const EventJournalEntry& other) {
    if (this == &other) {
        return *this;
    }
    sequence_number = other.sequence_number;
    event_id = other.event_id;
    kind = other.kind;
    priority = other.priority;
    dispatched_time_s = other.dispatched_time_s;
    dispatched_time_ns = other.dispatched_time_ns;
    rolled_back = other.rolled_back;
    prior_state = other.prior_state;
    return *this;
}

bool EventJournalEntry::operator==(const EventJournalEntry& other) const noexcept {
    return sequence_number == other.sequence_number &&
           event_id == other.event_id &&
           kind == other.kind &&
           priority == other.priority &&
           approx_eq(dispatched_time_s, other.dispatched_time_s) &&
           dispatched_time_ns == other.dispatched_time_ns &&
           rolled_back == other.rolled_back &&
           prior_state == other.prior_state;
}

EventValidationReport::EventValidationReport(const EventValidationReport& other)
    : valid(other.valid) {
    copy_vec(errors, other.errors);
    copy_vec(warnings, other.warnings);
}

EventValidationReport& EventValidationReport::operator=(const EventValidationReport& other) {
    if (this == &other) {
        return *this;
    }
    valid = other.valid;
    copy_vec(errors, other.errors);
    copy_vec(warnings, other.warnings);
    return *this;
}

EventReplayBundle::EventReplayBundle(const EventReplayBundle& other)
    : version(other.version),
      environment_tag(other.environment_tag),
      deterministic_seed(other.deterministic_seed),
      start_time_ns(other.start_time_ns),
      baseline_state(other.baseline_state) {
    copy_vec(scheduled_events, other.scheduled_events);
    copy_vec(journal, other.journal);
}

EventReplayBundle& EventReplayBundle::operator=(const EventReplayBundle& other) {
    if (this == &other) {
        return *this;
    }
    version = other.version;
    environment_tag = other.environment_tag;
    deterministic_seed = other.deterministic_seed;
    start_time_ns = other.start_time_ns;
    baseline_state = other.baseline_state;
    copy_vec(scheduled_events, other.scheduled_events);
    copy_vec(journal, other.journal);
    return *this;
}

bool EventReplayBundle::operator==(const EventReplayBundle& other) const noexcept {
    return version.major == other.version.major &&
           version.minor == other.version.minor &&
           version.patch == other.version.patch &&
           environment_tag == other.environment_tag &&
           deterministic_seed == other.deterministic_seed &&
           start_time_ns == other.start_time_ns &&
           baseline_state == other.baseline_state &&
           scheduled_events == other.scheduled_events &&
           journal == other.journal;
}

} // namespace firevision::simulation
