#include "firevision/simulation/scenario/scenario_types.hpp"

#include <cmath>

namespace firevision::simulation {

namespace {

template <typename T>
void copy_vec(std::vector<T>& dst, const std::vector<T>& src) {
    dst.clear();
    dst.reserve(src.size());
    for (const auto& x : src) {
        dst.push_back(x);
    }
}

bool near(double a, double b) noexcept {
    return std::fabs(a - b) <= 1e-6;
}

} // namespace

bool ScenarioBuildingConfig::operator==(const ScenarioBuildingConfig& o) const noexcept {
    return building_id == o.building_id && building_name == o.building_name &&
           map_revision == o.map_revision && floor_count == o.floor_count &&
           rooms_per_floor == o.rooms_per_floor && exits_per_floor == o.exits_per_floor &&
           near(floor_height_m, o.floor_height_m) && near(room_width_m, o.room_width_m) &&
           near(room_depth_m, o.room_depth_m) &&
           optional_building_json_path == o.optional_building_json_path;
}

bool FireOriginSpec::operator==(const FireOriginSpec& o) const noexcept {
    return origin_id == o.origin_id && floor_id == o.floor_id && room_id == o.room_id &&
           position == o.position && fuel_class == o.fuel_class &&
           near(initial_hrr_kw, o.initial_hrr_kw) &&
           near(initial_temperature_k, o.initial_temperature_k) &&
           near(initial_smoke_density, o.initial_smoke_density) &&
           near(ignition_delay_s, o.ignition_delay_s) &&
           near(explosion_overpressure_kpa, o.explosion_overpressure_kpa);
}

bool ScenarioWeatherSpec::operator==(const ScenarioWeatherSpec& o) const noexcept {
    return near(ambient_temperature_c, o.ambient_temperature_c) &&
           near(wind_speed_mps, o.wind_speed_mps) &&
           near(wind_heading_deg, o.wind_heading_deg) &&
           near(relative_humidity_pct, o.relative_humidity_pct) &&
           near(barometric_pressure_hpa, o.barometric_pressure_hpa) &&
           condition == o.condition;
}

ScenarioHvacSpec::ScenarioHvacSpec(const ScenarioHvacSpec& other)
    : active(other.active),
      supply_airflow_m3_per_s(other.supply_airflow_m3_per_s),
      exhaust_airflow_m3_per_s(other.exhaust_airflow_m3_per_s),
      smoke_damper_auto_close(other.smoke_damper_auto_close),
      pressurized_stairwells(other.pressurized_stairwells) {
    copy_vec(disabled_floor_ids, other.disabled_floor_ids);
}

ScenarioHvacSpec& ScenarioHvacSpec::operator=(const ScenarioHvacSpec& other) {
    if (this == &other) {
        return *this;
    }
    active = other.active;
    supply_airflow_m3_per_s = other.supply_airflow_m3_per_s;
    exhaust_airflow_m3_per_s = other.exhaust_airflow_m3_per_s;
    smoke_damper_auto_close = other.smoke_damper_auto_close;
    pressurized_stairwells = other.pressurized_stairwells;
    copy_vec(disabled_floor_ids, other.disabled_floor_ids);
    return *this;
}

bool ScenarioHvacSpec::operator==(const ScenarioHvacSpec& o) const noexcept {
    return active == o.active && near(supply_airflow_m3_per_s, o.supply_airflow_m3_per_s) &&
           near(exhaust_airflow_m3_per_s, o.exhaust_airflow_m3_per_s) &&
           smoke_damper_auto_close == o.smoke_damper_auto_close &&
           pressurized_stairwells == o.pressurized_stairwells &&
           disabled_floor_ids == o.disabled_floor_ids;
}

bool ScenarioOccupantSpawn::operator==(const ScenarioOccupantSpawn& o) const noexcept {
    return spawn_id == o.spawn_id && role == o.role && count == o.count &&
           floor_id == o.floor_id && room_id == o.room_id && position == o.position &&
           near(mobility_factor, o.mobility_factor) && label == o.label;
}

bool ScenarioFirefighterSpawn::operator==(const ScenarioFirefighterSpawn& o) const noexcept {
    return firefighter_id == o.firefighter_id && callsign == o.callsign &&
           squad_id == o.squad_id && entry_floor_id == o.entry_floor_id &&
           entry_room_id == o.entry_room_id && entry_position == o.entry_position &&
           near(initial_scba_bar, o.initial_scba_bar) && initial_behavior == o.initial_behavior;
}

bool ScenarioSensorSpec::operator==(const ScenarioSensorSpec& o) const noexcept {
    return sensor_id == o.sensor_id && type == o.type && floor_id == o.floor_id &&
           room_id == o.room_id && position == o.position && online == o.online &&
           faulted == o.faulted && near(battery_percent, o.battery_percent) &&
           near(signal_strength_dbm, o.signal_strength_dbm) &&
           near(drift_offset, o.drift_offset) && near(sampling_hz, o.sampling_hz);
}

bool ScenarioEvaluationCriterion::operator==(const ScenarioEvaluationCriterion& o) const noexcept {
    return criterion_id == o.criterion_id && title == o.title &&
           target_floor_id == o.target_floor_id && target_room_id == o.target_room_id &&
           near(deadline_s, o.deadline_s) && mandatory == o.mandatory;
}

bool ScenarioTimelineMilestone::operator==(const ScenarioTimelineMilestone& o) const noexcept {
    return near(offset_s, o.offset_s) && event_kind == o.event_kind && title == o.title &&
           target_floor_id == o.target_floor_id && target_room_id == o.target_room_id &&
           near(severity, o.severity) && payload_summary == o.payload_summary;
}

bool ScenarioConditionRule::operator==(const ScenarioConditionRule& o) const noexcept {
    return rule_id == o.rule_id && metric == o.metric && comparison == o.comparison &&
           near(threshold_value, o.threshold_value) && description == o.description;
}

ScenarioFacilitySnapshot::ScenarioFacilitySnapshot(const ScenarioFacilitySnapshot& other)
    : scenario_id(other.scenario_id),
      building_id(other.building_id),
      building_name(other.building_name),
      environment_tag(other.environment_tag),
      map_revision(other.map_revision) {
    copy_vec(floors, other.floors);
    copy_vec(rooms, other.rooms);
    copy_vec(exits, other.exits);
    copy_vec(staircases, other.staircases);
    copy_vec(elevators, other.elevators);
    copy_vec(sensors, other.sensors);
    copy_vec(initial_occupants, other.initial_occupants);
    copy_vec(initial_firefighters, other.initial_firefighters);
}

ScenarioFacilitySnapshot& ScenarioFacilitySnapshot::operator=(
    const ScenarioFacilitySnapshot& other) {
    if (this == &other) {
        return *this;
    }
    scenario_id = other.scenario_id;
    building_id = other.building_id;
    building_name = other.building_name;
    environment_tag = other.environment_tag;
    map_revision = other.map_revision;
    copy_vec(floors, other.floors);
    copy_vec(rooms, other.rooms);
    copy_vec(exits, other.exits);
    copy_vec(staircases, other.staircases);
    copy_vec(elevators, other.elevators);
    copy_vec(sensors, other.sensors);
    copy_vec(initial_occupants, other.initial_occupants);
    copy_vec(initial_firefighters, other.initial_firefighters);
    return *this;
}

ScenarioDefinition::ScenarioDefinition(const ScenarioDefinition& other)
    : scenario_id(other.scenario_id),
      preset(other.preset),
      name(other.name),
      description(other.description),
      environment_tag(other.environment_tag),
      version(other.version),
      deterministic_seed(other.deterministic_seed),
      tick_interval_ms(other.tick_interval_ms),
      duration_limit_s(other.duration_limit_s),
      start_time_ns(other.start_time_ns),
      building(other.building),
      weather(other.weather),
      hvac(other.hvac) {
    copy_vec(fire_origins, other.fire_origins);
    copy_vec(occupants, other.occupants);
    copy_vec(firefighters, other.firefighters);
    copy_vec(sensors, other.sensors);
    copy_vec(evaluation_criteria, other.evaluation_criteria);
    copy_vec(timeline, other.timeline);
    copy_vec(success_conditions, other.success_conditions);
    copy_vec(failure_conditions, other.failure_conditions);
}

ScenarioDefinition& ScenarioDefinition::operator=(const ScenarioDefinition& other) {
    if (this == &other) {
        return *this;
    }
    scenario_id = other.scenario_id;
    preset = other.preset;
    name = other.name;
    description = other.description;
    environment_tag = other.environment_tag;
    version = other.version;
    deterministic_seed = other.deterministic_seed;
    tick_interval_ms = other.tick_interval_ms;
    duration_limit_s = other.duration_limit_s;
    start_time_ns = other.start_time_ns;
    building = other.building;
    weather = other.weather;
    hvac = other.hvac;
    copy_vec(fire_origins, other.fire_origins);
    copy_vec(occupants, other.occupants);
    copy_vec(firefighters, other.firefighters);
    copy_vec(sensors, other.sensors);
    copy_vec(evaluation_criteria, other.evaluation_criteria);
    copy_vec(timeline, other.timeline);
    copy_vec(success_conditions, other.success_conditions);
    copy_vec(failure_conditions, other.failure_conditions);
    return *this;
}

std::uint32_t ScenarioDefinition::total_occupant_count() const noexcept {
    std::uint32_t sum = 0U;
    for (const auto& o : occupants) {
        sum += o.count;
    }
    return sum;
}

bool ScenarioDefinition::operator==(const ScenarioDefinition& o) const noexcept {
    return scenario_id == o.scenario_id && preset == o.preset && name == o.name &&
           description == o.description && environment_tag == o.environment_tag &&
           version.major == o.version.major && version.minor == o.version.minor &&
           version.patch == o.version.patch && deterministic_seed == o.deterministic_seed &&
           tick_interval_ms == o.tick_interval_ms && near(duration_limit_s, o.duration_limit_s) &&
           start_time_ns == o.start_time_ns && building == o.building &&
           fire_origins == o.fire_origins && weather == o.weather && hvac == o.hvac &&
           occupants == o.occupants && firefighters == o.firefighters && sensors == o.sensors &&
           evaluation_criteria == o.evaluation_criteria && timeline == o.timeline &&
           success_conditions == o.success_conditions &&
           failure_conditions == o.failure_conditions;
}

ScenarioValidationReport::ScenarioValidationReport(const ScenarioValidationReport& other)
    : valid(other.valid) {
    copy_vec(errors, other.errors);
    copy_vec(warnings, other.warnings);
}

ScenarioValidationReport& ScenarioValidationReport::operator=(
    const ScenarioValidationReport& other) {
    if (this == &other) {
        return *this;
    }
    valid = other.valid;
    copy_vec(errors, other.errors);
    copy_vec(warnings, other.warnings);
    return *this;
}

ScenarioOutcomeEvaluation::ScenarioOutcomeEvaluation(const ScenarioOutcomeEvaluation& other)
    : status(other.status),
      completion_ratio(other.completion_ratio),
      scenario_score(other.scenario_score) {
    copy_vec(satisfied_success_rules, other.satisfied_success_rules);
    copy_vec(triggered_failure_rules, other.triggered_failure_rules);
}

ScenarioOutcomeEvaluation& ScenarioOutcomeEvaluation::operator=(
    const ScenarioOutcomeEvaluation& other) {
    if (this == &other) {
        return *this;
    }
    status = other.status;
    completion_ratio = other.completion_ratio;
    scenario_score = other.scenario_score;
    copy_vec(satisfied_success_rules, other.satisfied_success_rules);
    copy_vec(triggered_failure_rules, other.triggered_failure_rules);
    return *this;
}

} // namespace firevision::simulation
