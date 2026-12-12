#include "firevision/simulation/physics/fire_dynamics_types.hpp"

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

bool FireDynamicsPortal::operator==(const FireDynamicsPortal& other) const noexcept {
    return portal_id == other.portal_id &&
           from_room_id == other.from_room_id &&
           to_room_id == other.to_room_id &&
           door_id == other.door_id &&
           approx_eq(opening_area_m2, other.opening_area_m2) &&
           is_vertical_shaft == other.is_vertical_shaft &&
           open == other.open;
}

FireDynamicsHvacState::FireDynamicsHvacState(const FireDynamicsHvacState& other)
    : active(other.active),
      power_available(other.power_available),
      supply_airflow_m3_per_s(other.supply_airflow_m3_per_s),
      exhaust_airflow_m3_per_s(other.exhaust_airflow_m3_per_s),
      smoke_damper_auto_close(other.smoke_damper_auto_close),
      smoke_dampers_closed(other.smoke_dampers_closed),
      pressurized_stairwells(other.pressurized_stairwells) {
    copy_vec(disabled_floor_ids, other.disabled_floor_ids);
}

FireDynamicsHvacState& FireDynamicsHvacState::operator=(const FireDynamicsHvacState& other) {
    if (this == &other) {
        return *this;
    }
    active = other.active;
    power_available = other.power_available;
    supply_airflow_m3_per_s = other.supply_airflow_m3_per_s;
    exhaust_airflow_m3_per_s = other.exhaust_airflow_m3_per_s;
    smoke_damper_auto_close = other.smoke_damper_auto_close;
    smoke_dampers_closed = other.smoke_dampers_closed;
    pressurized_stairwells = other.pressurized_stairwells;
    copy_vec(disabled_floor_ids, other.disabled_floor_ids);
    return *this;
}

bool FireDynamicsHvacState::operator==(const FireDynamicsHvacState& other) const noexcept {
    return active == other.active &&
           power_available == other.power_available &&
           approx_eq(supply_airflow_m3_per_s, other.supply_airflow_m3_per_s) &&
           approx_eq(exhaust_airflow_m3_per_s, other.exhaust_airflow_m3_per_s) &&
           smoke_damper_auto_close == other.smoke_damper_auto_close &&
           smoke_dampers_closed == other.smoke_dampers_closed &&
           pressurized_stairwells == other.pressurized_stairwells &&
           disabled_floor_ids == other.disabled_floor_ids;
}

bool FireDynamicsRoomState::operator==(const FireDynamicsRoomState& other) const noexcept {
    return room_id == other.room_id &&
           floor_id == other.floor_id &&
           zone_id == other.zone_id &&
           approx_eq(area_m2, other.area_m2) &&
           approx_eq(volume_m3, other.volume_m3) &&
           is_stairwell == other.is_stairwell &&
           material_class == other.material_class &&
           approx_eq(initial_fuel_mj, other.initial_fuel_mj) &&
           approx_eq(remaining_fuel_mj, other.remaining_fuel_mj) &&
           ignited == other.ignited &&
           flashover_occurred == other.flashover_occurred &&
           backdraft_occurred == other.backdraft_occurred &&
           approx_eq(backdraft_risk, other.backdraft_risk) &&
           sprinkler_installed == other.sprinkler_installed &&
           sprinkler_active == other.sprinkler_active &&
           approx_eq(manual_suppression_kw, other.manual_suppression_kw) &&
           window_open == other.window_open &&
           approx_eq(heat_release_rate_kw, other.heat_release_rate_kw) &&
           approx_eq(heat_flux_kw_m2, other.heat_flux_kw_m2) &&
           approx_eq(temperature_c, other.temperature_c) &&
           approx_eq(smoke_density_ratio, other.smoke_density_ratio) &&
           approx_eq(visibility_m, other.visibility_m) &&
           approx_eq(oxygen_fraction, other.oxygen_fraction) &&
           approx_eq(co_ppm, other.co_ppm) &&
           approx_eq(co2_ppm, other.co2_ppm) &&
           approx_eq(unburned_gas_ppm, other.unburned_gas_ppm) &&
           approx_eq(toxicity_index, other.toxicity_index) &&
           approx_eq(humidity_pct, other.humidity_pct) &&
           approx_eq(pressure_kpa, other.pressure_kpa) &&
           approx_eq(burn_time_s, other.burn_time_s) &&
           environment_tag == other.environment_tag;
}

} // namespace firevision::simulation
