#ifndef FIREVISION_SIMULATION_PHYSICS_FIRE_DYNAMICS_TYPES_HPP
#define FIREVISION_SIMULATION_PHYSICS_FIRE_DYNAMICS_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "firevision/sensors/fire_prediction_types.hpp"
#include "firevision/simulation/scenario/scenario_types.hpp"
#include "firevision/simulation/simulation_types.hpp"

namespace firevision::simulation {

struct FireDynamicsPortal {
    std::uint64_t portal_id{0U};
    std::uint64_t from_room_id{0U};
    std::uint64_t to_room_id{0U};
    std::uint64_t door_id{0U};
    double opening_area_m2{2.0};
    bool is_vertical_shaft{false};
    bool open{true};

    [[nodiscard]] bool operator==(const FireDynamicsPortal& other) const noexcept;
};

struct FireDynamicsHvacState {
    bool active{true};
    bool power_available{true};
    double supply_airflow_m3_per_s{4.0};
    double exhaust_airflow_m3_per_s{4.5};
    bool smoke_damper_auto_close{true};
    bool smoke_dampers_closed{false};
    bool pressurized_stairwells{true};
    std::vector<std::uint64_t> disabled_floor_ids{};

    FireDynamicsHvacState() = default;
    ~FireDynamicsHvacState() = default;
    FireDynamicsHvacState(const FireDynamicsHvacState& other);
    FireDynamicsHvacState& operator=(const FireDynamicsHvacState& other);
    FireDynamicsHvacState(FireDynamicsHvacState&&) noexcept = default;
    FireDynamicsHvacState& operator=(FireDynamicsHvacState&&) noexcept = default;

    [[nodiscard]] bool operator==(const FireDynamicsHvacState& other) const noexcept;
};

struct FireDynamicsRoomState {
    std::uint64_t room_id{0U};
    std::uint64_t floor_id{1U};
    std::uint64_t zone_id{1U};
    double area_m2{64.0};
    double volume_m3{204.8};
    bool is_stairwell{false};

    sensors::FireMaterialClass material_class{sensors::FireMaterialClass::StandardCommercial};
    sensors::MaterialCombustionProfile material{
        sensors::default_material_profile(sensors::FireMaterialClass::StandardCommercial)};
    double initial_fuel_mj{25600.0};
    double remaining_fuel_mj{25600.0};

    bool ignited{false};
    bool flashover_occurred{false};
    bool backdraft_occurred{false};
    double backdraft_risk{0.0};
    bool sprinkler_installed{true};
    bool sprinkler_active{false};
    double manual_suppression_kw{0.0};
    bool window_open{false};

    double heat_release_rate_kw{0.0};
    double heat_flux_kw_m2{0.0};
    double temperature_c{22.0};
    double smoke_density_ratio{0.0}; // 0..1
    double visibility_m{30.0};
    double oxygen_fraction{0.2095};
    double co_ppm{0.0};
    double co2_ppm{420.0};
    double unburned_gas_ppm{0.0};
    double toxicity_index{0.0};
    double humidity_pct{45.0};
    double pressure_kpa{101.325};
    double burn_time_s{0.0};

    std::string environment_tag{kSimulatedEnvironmentTag};

    [[nodiscard]] bool operator==(const FireDynamicsRoomState& other) const noexcept;
};

struct FireDynamicsMetrics {
    std::size_t total_rooms{0U};
    std::size_t burning_rooms{0U};
    std::size_t flashover_rooms{0U};
    std::size_t backdraft_events{0U};
    std::size_t sprinklers_active{0U};
    std::size_t affected_floors{0U};
    double total_hrr_kw{0.0};
    double max_temperature_c{22.0};
    double max_smoke_density_ratio{0.0};
    double min_visibility_m{30.0};
    double max_co_ppm{0.0};
    double max_toxicity_index{0.0};
    std::uint64_t bus_published_count{0U};
};

} // namespace firevision::simulation

#endif // FIREVISION_SIMULATION_PHYSICS_FIRE_DYNAMICS_TYPES_HPP
