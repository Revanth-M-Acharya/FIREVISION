#include "firevision/simulation/physics/fire_dynamics_simulator.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

namespace firevision::simulation {

namespace {

bool contains_u64(const std::vector<std::uint64_t>& vec, std::uint64_t id) noexcept {
    return id != 0U && std::find(vec.begin(), vec.end(), id) != vec.end();
}

double ambient_pressure_kpa(const ScenarioWeatherSpec& w) noexcept {
    return std::clamp(w.barometric_pressure_hpa * 0.1, 80.0, 110.0);
}

void init_room_material(FireDynamicsRoomState& rm, sensors::FireMaterialClass mc) {
    rm.material_class = mc;
    rm.material = sensors::default_material_profile(mc);
    rm.initial_fuel_mj = rm.material.fuel_load_mj_per_m2 * std::max(4.0, rm.area_m2);
    rm.remaining_fuel_mj = rm.initial_fuel_mj;
}

} // namespace

FireDynamicsSimulator::FireDynamicsSimulator(std::string simulator_id,
                                             std::uint64_t start_time_ns)
    : id_(std::move(simulator_id)),
      start_time_ns_(start_time_ns),
      sim_clock_(id_ + "-clock", start_time_ns, time::ClockDomain::Steady) {}

void FireDynamicsSimulator::attach_event_bus(events::EventBus* bus) noexcept {
    std::lock_guard<std::mutex> lk(mutex_);
    event_bus_ = bus;
}

core::Status FireDynamicsSimulator::init_from_scenario(
    const ScenarioDefinition& scenario,
    const ScenarioFacilitySnapshot& facility) {
    if (scenario.environment_tag != kSimulatedEnvironmentTag ||
        facility.environment_tag != kSimulatedEnvironmentTag) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Scenario and facility must carry SIMULATED tag");
    }

    std::lock_guard<std::mutex> lk(mutex_);
    rooms_.clear();
    portals_.clear();
    delayed_origins_.clear();
    backdraft_events_ = 0U;

    weather_ = scenario.weather;
    hvac_.active = scenario.hvac.active;
    hvac_.power_available = true;
    hvac_.supply_airflow_m3_per_s = scenario.hvac.supply_airflow_m3_per_s;
    hvac_.exhaust_airflow_m3_per_s = scenario.hvac.exhaust_airflow_m3_per_s;
    hvac_.smoke_damper_auto_close = scenario.hvac.smoke_damper_auto_close;
    hvac_.smoke_dampers_closed = false;
    hvac_.pressurized_stairwells = scenario.hvac.pressurized_stairwells;
    hvac_.disabled_floor_ids = scenario.hvac.disabled_floor_ids;

    const double base_p = ambient_pressure_kpa(weather_);
    std::map<std::uint64_t, std::vector<std::uint64_t>> rooms_by_floor;
    for (const auto& r : facility.rooms) {
        FireDynamicsRoomState st{};
        st.room_id = r.room_id;
        st.floor_id = r.floor_id;
        st.zone_id = r.floor_id;
        st.area_m2 = std::max(9.0, (r.max_x_m - r.min_x_m) * (r.max_y_m - r.min_y_m));
        st.volume_m3 = st.area_m2 * std::max(2.2, r.ceiling_height_m);
        st.temperature_c = weather_.ambient_temperature_c;
        st.humidity_pct = weather_.relative_humidity_pct;
        st.pressure_kpa = base_p;
        init_room_material(st, sensors::FireMaterialClass::StandardCommercial);
        rooms_.emplace(st.room_id, st);
        rooms_by_floor[r.floor_id].push_back(r.room_id);
    }

    // Horizontal portals along each floor
    std::uint64_t pid = 1U;
    std::uint64_t did = 50000U;
    for (auto& kv : rooms_by_floor) {
        auto& ids = kv.second;
        std::sort(ids.begin(), ids.end());
        for (std::size_t i = 0U; i + 1U < ids.size(); ++i) {
            const auto a = ids[i];
            const auto b = ids[i + 1U];
            const auto cur_did = did++;
            portals_.push_back(FireDynamicsPortal{pid++, a, b, cur_did, 2.0, false, true});
            portals_.push_back(FireDynamicsPortal{pid++, b, a, cur_did, 2.0, false, true});
        }
    }

    // Stairwell vertical shaft portals across floors
    for (const auto& sc : facility.staircases) {
        std::vector<std::uint64_t> shaft_rooms;
        for (const auto& kv : rooms_by_floor) {
            if (kv.first >= sc.min_floor_id && kv.first <= sc.max_floor_id && !kv.second.empty()) {
                const auto rid = kv.second.front();
                rooms_[rid].is_stairwell = true;
                shaft_rooms.push_back(rid);
            }
        }
        for (std::size_t i = 0U; i + 1U < shaft_rooms.size(); ++i) {
            portals_.push_back(
                FireDynamicsPortal{pid++, shaft_rooms[i], shaft_rooms[i + 1U], 0U, 2.8, true, true});
            portals_.push_back(
                FireDynamicsPortal{pid++, shaft_rooms[i + 1U], shaft_rooms[i], 0U, 2.8, true, true});
        }
    }

    // Apply initial fire origins or queue delayed ignitions
    for (const auto& fo : scenario.fire_origins) {
        if (auto it = rooms_.find(fo.room_id); it != rooms_.end()) {
            init_room_material(it->second, fo.fuel_class);
            if (fo.ignition_delay_s <= 0.0) {
                auto& r = it->second;
                r.ignited = true;
                r.heat_release_rate_kw = std::max(50.0, fo.initial_hrr_kw);
                r.temperature_c = std::max(r.temperature_c, fo.initial_temperature_k - 273.15);
                r.smoke_density_ratio = std::clamp(fo.initial_smoke_density, 0.0, 1.0);
                r.pressure_kpa += fo.explosion_overpressure_kpa;
            } else {
                delayed_origins_.push_back(fo);
            }
        }
    }

    initial_rooms_ = rooms_;
    initial_portals_ = portals_;
    initial_hvac_ = hvac_;
    initial_delayed_origins_ = delayed_origins_;
    sim_clock_.set_time(time::Timestamp(start_time_ns_, time::ClockDomain::Steady));
    return core::Status::success();
}

core::Status FireDynamicsSimulator::add_room(FireDynamicsRoomState room) {
    if (room.room_id == 0U || room.environment_tag != kSimulatedEnvironmentTag) {
        return core::Status::failure(core::ErrorCode::InvalidArgument,
                                     "Room must have non-zero ID and SIMULATED tag");
    }
    std::lock_guard<std::mutex> lk(mutex_);
    if (rooms_.find(room.room_id) != rooms_.end()) {
        return core::Status::failure(core::ErrorCode::AlreadyExists, "Duplicate room_id");
    }
    if (room.initial_fuel_mj <= 0.0) {
        init_room_material(room, room.material_class);
    }
    rooms_.emplace(room.room_id, room);
    initial_rooms_.emplace(room.room_id, room);
    return core::Status::success();
}

void FireDynamicsSimulator::add_portal(FireDynamicsPortal portal) {
    std::lock_guard<std::mutex> lk(mutex_);
    portals_.push_back(portal);
    initial_portals_.push_back(portal);
}

void FireDynamicsSimulator::set_hvac(FireDynamicsHvacState hvac) {
    std::lock_guard<std::mutex> lk(mutex_);
    hvac_ = std::move(hvac);
    initial_hvac_ = hvac_;
}

void FireDynamicsSimulator::set_weather(ScenarioWeatherSpec weather) {
    std::lock_guard<std::mutex> lk(mutex_);
    weather_ = std::move(weather);
}

core::Status FireDynamicsSimulator::ignite_room(std::uint64_t room_id,
                                                double hrr_kw,
                                                double smoke_density,
                                                double temp_c) {
    std::lock_guard<std::mutex> lk(mutex_);
    auto it = rooms_.find(room_id);
    if (it == rooms_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Room not found");
    }
    it->second.ignited = true;
    it->second.heat_release_rate_kw = std::max(it->second.heat_release_rate_kw, hrr_kw);
    it->second.smoke_density_ratio =
        std::max(it->second.smoke_density_ratio, std::clamp(smoke_density, 0.0, 1.0));
    it->second.temperature_c = std::max(it->second.temperature_c, temp_c);
    return core::Status::success();
}

core::Status FireDynamicsSimulator::set_suppression(std::uint64_t room_id,
                                                    double suppression_kw,
                                                    bool activate_sprinkler) {
    std::lock_guard<std::mutex> lk(mutex_);
    auto it = rooms_.find(room_id);
    if (it == rooms_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Room not found");
    }
    it->second.manual_suppression_kw = std::max(0.0, suppression_kw);
    if (activate_sprinkler) {
        it->second.sprinkler_active = true;
    }
    return core::Status::success();
}

core::Status FireDynamicsSimulator::set_door_open(std::uint64_t door_id, bool open) {
    std::lock_guard<std::mutex> lk(mutex_);
    std::size_t hits = 0U;
    for (auto& p : portals_) {
        if (p.door_id == door_id) {
            p.open = open;
            ++hits;
        }
    }
    if (hits == 0U) {
        return core::Status::failure(core::ErrorCode::NotFound, "Door portal not found");
    }
    return core::Status::success();
}

core::Status FireDynamicsSimulator::set_window_open(std::uint64_t room_id, bool open) {
    std::lock_guard<std::mutex> lk(mutex_);
    auto it = rooms_.find(room_id);
    if (it == rooms_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Room not found");
    }
    it->second.window_open = open;
    return core::Status::success();
}

void FireDynamicsSimulator::step(double dt_seconds,
                                 const SimulationWorldEffectsSnapshot& effects) {
    if (!std::isfinite(dt_seconds) || dt_seconds <= 0.0) {
        return;
    }

    std::lock_guard<std::mutex> lk(mutex_);
    apply_injected_effects_locked(effects);

    const std::size_t substeps =
        std::max<std::size_t>(1U, static_cast<std::size_t>(std::ceil(dt_seconds / 0.5)));
    const double sub_dt = dt_seconds / static_cast<double>(substeps);

    for (std::size_t s = 0U; s < substeps; ++s) {
        const std::uint64_t next_ns =
            sim_clock_.now().nanoseconds() +
            static_cast<std::uint64_t>(std::llround(sub_dt * 1'000'000'000.0));
        sim_clock_.set_time(time::Timestamp(next_ns, time::ClockDomain::Steady));
        const double elapsed_s =
            static_cast<double>(next_ns - start_time_ns_) / 1'000'000'000.0;
        step_substep_locked(sub_dt, elapsed_s);
    }
}

void FireDynamicsSimulator::apply_injected_effects_locked(
    const SimulationWorldEffectsSnapshot& effects) {
    for (const auto& dv : effects.door_open_states) {
        for (auto& p : portals_) {
            if (p.door_id == dv.first) {
                p.open = dv.second;
            }
        }
    }
    if (effects.global_power_failed) {
        hvac_.power_available = false;
    }
    for (const auto fid : effects.power_failed_floors) {
        if (!contains_u64(hvac_.disabled_floor_ids, fid)) {
            hvac_.disabled_floor_ids.push_back(fid);
        }
    }
    for (const auto& ov : effects.manual_overrides) {
        if (ov.key == "ventilation.mode" && ov.value == "purge") {
            hvac_.active = true;
            hvac_.smoke_dampers_closed = false;
            hvac_.exhaust_airflow_m3_per_s = std::max(hvac_.exhaust_airflow_m3_per_s, 10.0);
        }
    }
    for (const auto& kv : effects.room_effects) {
        auto rit = rooms_.find(kv.first);
        if (rit == rooms_.end()) {
            continue;
        }
        auto& rm = rit->second;
        const auto& ef = kv.second;
        if (ef.has_active_fire && !rm.ignited) {
            rm.ignited = true;
            rm.heat_release_rate_kw = std::max(120.0, ef.fire_intensity_kw);
        }
        if (ef.flashover_occurred && !rm.flashover_occurred) {
            rm.ignited = true;
            rm.flashover_occurred = true;
            rm.temperature_c = std::max(rm.temperature_c, 640.0);
            rm.heat_release_rate_kw = std::max(rm.heat_release_rate_kw, 3200.0);
        }
        if (ef.smoke_density_ratio > 0.0) {
            rm.smoke_density_ratio = std::max(rm.smoke_density_ratio, ef.smoke_density_ratio);
        }
        if (ef.gas_ppm > 0.0) {
            rm.unburned_gas_ppm = std::max(rm.unburned_gas_ppm, ef.gas_ppm);
        }
        if (ef.water_depth_m > 0.0) {
            rm.manual_suppression_kw = std::max(rm.manual_suppression_kw, ef.water_depth_m * 400.0);
        }
        if (ef.explosion_damage_ratio > 0.0) {
            rm.pressure_kpa = std::max(rm.pressure_kpa,
                                       ambient_pressure_kpa(weather_) + ef.explosion_damage_ratio * 25.0);
            rm.ignited = true;
        }
    }
}

void FireDynamicsSimulator::step_substep_locked(double dt_s, double elapsed_s) {
    // Trigger delayed scenario ignitions
    std::vector<FireOriginSpec> still_delayed;
    for (const auto& fo : delayed_origins_) {
        if (elapsed_s >= fo.ignition_delay_s) {
            if (auto it = rooms_.find(fo.room_id); it != rooms_.end()) {
                it->second.ignited = true;
                it->second.heat_release_rate_kw =
                    std::max(it->second.heat_release_rate_kw, fo.initial_hrr_kw);
                it->second.temperature_c =
                    std::max(it->second.temperature_c, fo.initial_temperature_k - 273.15);
                it->second.smoke_density_ratio =
                    std::max(it->second.smoke_density_ratio, fo.initial_smoke_density);
                emit_room_bus_event_locked(events::SupportedEventKind::FireChanged, fo.room_id,
                                           "Delayed fire origin ignited",
                                           events::EventPriority::Critical, elapsed_s);
            }
        } else {
            still_delayed.push_back(fo);
        }
    }
    delayed_origins_ = std::move(still_delayed);

    // Precompute room connectivity metrics (open doors / vents)
    std::map<std::uint64_t, double> room_open_area;
    for (const auto& p : portals_) {
        if (p.open) {
            room_open_area[p.from_room_id] += p.opening_area_m2;
        }
    }

    const double base_p = ambient_pressure_kpa(weather_);
    const double amb_t = weather_.ambient_temperature_c;

    // 1. Per-room combustion, ventilation, O2, flashover, backdraft, suppression, and species
    for (auto& kv : rooms_) {
        auto& rm = kv.second;
        const double open_area = room_open_area[rm.room_id];
        const double window_vent = rm.window_open ? (2.2 * (1.0 + weather_.wind_speed_mps * 0.08)) : 0.0;
        const bool hvac_floor_on = hvac_.active && hvac_.power_available && !hvac_.smoke_dampers_closed &&
                                   !contains_u64(hvac_.disabled_floor_ids, rm.floor_id);
        const double hvac_ach = hvac_floor_on
                                    ? (hvac_.supply_airflow_m3_per_s + hvac_.exhaust_airflow_m3_per_s) /
                                          std::max(40.0, rm.volume_m3)
                                    : 0.0;
        const double vent_rate = 0.001 + 0.008 * open_area + 0.015 * window_vent + hvac_ach;

        // Pressure relaxes gradually toward ambient unless boosted by explosion/backdraft
        rm.pressure_kpa = base_p + (rm.pressure_kpa - base_p) * std::exp(-0.6 * dt_s);

        // Fresh air replenishment vs oxygen starvation risk
        const double prev_o2 = rm.oxygen_fraction;
        const double o2_inflow = vent_rate * (0.2095 - rm.oxygen_fraction) * dt_s * 3.0;
        rm.oxygen_fraction = std::clamp(rm.oxygen_fraction + o2_inflow, 0.04, 0.2095);

        // Backdraft buildup (hot oxygen-starved room with closed boundaries) & sudden air trigger
        if (rm.temperature_c >= 230.0 && rm.oxygen_fraction <= 0.148) {
            rm.unburned_gas_ppm = std::min(15000.0, rm.unburned_gas_ppm + 220.0 * dt_s);
            rm.backdraft_risk = std::min(1.0, rm.backdraft_risk + 0.06 * dt_s);
        } else {
            rm.backdraft_risk = std::max(0.0, rm.backdraft_risk - 0.05 * dt_s);
        }

        if (rm.backdraft_risk >= 0.55 && !rm.backdraft_occurred &&
            (open_area > 0.0 || rm.window_open) && rm.oxygen_fraction >= prev_o2 + 0.002) {
            rm.backdraft_occurred = true;
            rm.ignited = true;
            ++backdraft_events_;
            rm.pressure_kpa = base_p + 28.0;
            rm.temperature_c += 340.0;
            rm.heat_release_rate_kw += 2200.0;
            rm.unburned_gas_ppm *= 0.25;
            emit_room_bus_event_locked(events::SupportedEventKind::FireChanged, rm.room_id,
                                       "Backdraft explosion triggered by rapid ventilation inflow",
                                       events::EventPriority::Critical, elapsed_s);
        }

        // Auto-sprinkler activation at thermal ceiling setpoint (~68C)
        if (rm.sprinkler_installed && !rm.sprinkler_active && rm.temperature_c >= 68.0) {
            rm.sprinkler_active = true;
            emit_room_bus_event_locked(events::SupportedEventKind::HazardChanged, rm.room_id,
                                       "Fire sprinkler head activated",
                                       events::EventPriority::High, elapsed_s);
        }

        // Material combustion & HRR dynamics
        if (rm.ignited && rm.remaining_fuel_mj > 0.0) {
            rm.burn_time_s += dt_s;
            const double max_fuel_hrr = rm.material.peak_hrr_kw_per_m2 * rm.area_m2;
            const double o2_factor = std::clamp((rm.oxygen_fraction - 0.08) / 0.12, 0.05, 1.0);
            const double vent_cap =
                std::max(150.0, (open_area * 1.4 + (rm.window_open ? 2.5 : 0.35)) * 750.0);
            const double target_cap = std::min(max_fuel_hrr, vent_cap);

            // t-squared-like ramp scaled by material alpha (fuel- & ventilation-capped)
            const double growth_rate =
                std::max(0.5, rm.material.growth_alpha_kw_per_s2 *
                                  std::max(1.0, rm.burn_time_s) * 20.0);
            if (rm.heat_release_rate_kw < target_cap) {
                rm.heat_release_rate_kw = std::min(
                    target_cap, rm.heat_release_rate_kw + growth_rate * o2_factor * dt_s);
            } else {
                rm.heat_release_rate_kw = std::max(
                    target_cap, rm.heat_release_rate_kw - 45.0 * dt_s);
            }

            // Flashover transition
            const double temp_k = rm.temperature_c + 273.15;
            if (!rm.flashover_occurred && temp_k >= rm.material.flashover_temp_k &&
                rm.oxygen_fraction >= 0.13) {
                rm.flashover_occurred = true;
                rm.heat_release_rate_kw = std::min(
                    max_fuel_hrr, std::max(rm.heat_release_rate_kw * 2.2, 2400.0));
                rm.smoke_density_ratio = std::min(1.0, rm.smoke_density_ratio + 0.35);
                emit_room_bus_event_locked(events::SupportedEventKind::FireChanged, rm.room_id,
                                           "Room reached flashover",
                                           events::EventPriority::Critical, elapsed_s);
            }

            // Suppression cooling & fire knockdown
            const double supp_kw =
                (rm.sprinkler_active ? 280.0 : 0.0) + rm.manual_suppression_kw;
            if (supp_kw > 0.0) {
                rm.heat_release_rate_kw = std::max(0.0, rm.heat_release_rate_kw - supp_kw * 0.45 * dt_s);
                if (rm.heat_release_rate_kw <= 5.0) {
                    rm.ignited = false;
                    rm.heat_release_rate_kw = 0.0;
                }
            }

            // Consume fuel & oxygen
            const double mj_burned = (rm.heat_release_rate_kw * 0.001) * dt_s;
            rm.remaining_fuel_mj = std::max(0.0, rm.remaining_fuel_mj - mj_burned);
            if (rm.remaining_fuel_mj <= 0.0) {
                rm.ignited = false;
                rm.heat_release_rate_kw = 0.0;
            }
            const double o2_used = (rm.heat_release_rate_kw / std::max(50.0, rm.volume_m3)) * 0.0014 * dt_s;
            rm.oxygen_fraction = std::max(0.04, rm.oxygen_fraction - o2_used);
        }

        // Gas energy balance (heat generation vs boundary losses + sprinkler/vent cooling)
        const double effective_cool =
            0.015 + vent_rate * 0.75 + (rm.sprinkler_active ? 0.045 : 0.0) +
            (rm.manual_suppression_kw > 0.0 ? 0.03 : 0.0);
        const double heat_gain =
            (rm.heat_release_rate_kw * 0.95) / std::max(40.0, rm.volume_m3 * 0.18);
        const double dT = (heat_gain - effective_cool * (rm.temperature_c - amb_t)) * dt_s;
        rm.temperature_c = std::clamp(rm.temperature_c + dT, amb_t - 5.0, 1150.0);
        rm.heat_flux_kw_m2 =
            std::max(0.0, (rm.heat_release_rate_kw / std::max(9.0, rm.area_m2)) * 0.22 +
                              std::max(0.0, rm.temperature_c - 60.0) * 0.04);

        // Smoke, CO, CO2, humidity, visibility & toxicity
        const double incomplete_factor = rm.oxygen_fraction < 0.16 ? 2.8 : 1.0;
        const double soot_gen =
            (rm.heat_release_rate_kw / std::max(40.0, rm.volume_m3)) * rm.material.soot_yield *
            incomplete_factor * 0.04 * dt_s;
        const double smoke_clear = (vent_rate * 0.9 + (rm.sprinkler_active ? 0.025 : 0.0)) *
                                   rm.smoke_density_ratio * dt_s;
        rm.smoke_density_ratio = std::clamp(rm.smoke_density_ratio + soot_gen - smoke_clear, 0.0, 1.0);
        rm.visibility_m =
            std::clamp(3.0 / std::max(0.10, rm.smoke_density_ratio * 8.0), 0.2, 30.0);

        const double co_gen =
            (rm.heat_release_rate_kw / std::max(40.0, rm.volume_m3)) *
            rm.material.co_yield_factor * incomplete_factor * 42.0 * dt_s;
        const double co2_gen =
            (rm.heat_release_rate_kw / std::max(40.0, rm.volume_m3)) * 220.0 * dt_s;
        rm.co_ppm = std::clamp(rm.co_ppm + co_gen - vent_rate * rm.co_ppm * dt_s, 0.0, 10000.0);
        rm.co2_ppm = std::clamp(rm.co2_ppm + co2_gen - vent_rate * (rm.co2_ppm - 420.0) * dt_s,
                                420.0, 120000.0);
        rm.unburned_gas_ppm = std::max(0.0, rm.unburned_gas_ppm * std::exp(-vent_rate * dt_s));
        rm.humidity_pct =
            std::clamp(rm.sprinkler_active ? rm.humidity_pct + 4.0 * dt_s
                                           : rm.humidity_pct - std::max(0.0, rm.temperature_c - 60.0) * 0.05 * dt_s,
                       10.0, 100.0);
        rm.toxicity_index = std::min(
            5.0, (rm.co_ppm / 1500.0) + ((rm.co2_ppm - 420.0) / 30000.0) +
                     rm.smoke_density_ratio * 0.45 +
                     std::max(0.0, rm.temperature_c - 65.0) / 250.0);

        // Smoke damper trip check
        if (hvac_.smoke_damper_auto_close && !hvac_.smoke_dampers_closed &&
            (rm.smoke_density_ratio >= 0.25 || rm.temperature_c >= 65.0)) {
            hvac_.smoke_dampers_closed = true;
            emit_room_bus_event_locked(events::SupportedEventKind::EnvironmentChanged, rm.room_id,
                                       "HVAC smoke dampers closed automatically",
                                       events::EventPriority::High, elapsed_s);
        }
    }

    // 2. Inter-room buoyant smoke/heat spread, horizontal room ignition & upward floor spread
    struct DeltaFlux {
        double dtemp{0.0};
        double dsmoke{0.0};
        double dco{0.0};
    };
    std::map<std::uint64_t, DeltaFlux> deltas;

    for (const auto& p : portals_) {
        const auto fit = rooms_.find(p.from_room_id);
        const auto tit = rooms_.find(p.to_room_id);
        if (fit == rooms_.end() || tit == rooms_.end()) {
            continue;
        }
        const auto& src = fit->second;
        const auto& dst = tit->second;
        if (src.temperature_c <= dst.temperature_c && src.smoke_density_ratio <= dst.smoke_density_ratio) {
            continue;
        }

        double cond = p.open ? (0.04 * p.opening_area_m2) : 0.0015;
        if (p.is_vertical_shaft || dst.floor_id > src.floor_id) {
            cond *= 1.85; // buoyant upward vertical stack effect across floors
        }
        if (dst.is_stairwell && hvac_.pressurized_stairwells && hvac_.power_available && p.open) {
            cond *= 0.35; // stairwell pressurization resists smoke ingress
        }

        const double temp_diff = std::max(0.0, src.temperature_c - dst.temperature_c);
        const double smoke_diff = std::max(0.0, src.smoke_density_ratio - dst.smoke_density_ratio);
        const double co_diff = std::max(0.0, src.co_ppm - dst.co_ppm);

        deltas[dst.room_id].dtemp += cond * temp_diff * dt_s * src.material.flame_spread_multiplier;
        deltas[dst.room_id].dsmoke += cond * smoke_diff * dt_s * 1.4;
        deltas[dst.room_id].dco += cond * co_diff * dt_s;
    }

    for (const auto& kv : deltas) {
        auto& dst = rooms_.at(kv.first);
        dst.temperature_c = std::min(1150.0, dst.temperature_c + kv.second.dtemp);
        dst.smoke_density_ratio = std::clamp(dst.smoke_density_ratio + kv.second.dsmoke, 0.0, 1.0);
        dst.co_ppm = std::min(10000.0, dst.co_ppm + kv.second.dco);
        dst.visibility_m =
            std::clamp(3.0 / std::max(0.10, dst.smoke_density_ratio * 8.0), 0.2, 30.0);

        if (!dst.ignited && dst.remaining_fuel_mj > 1.0 &&
            (dst.temperature_c + 273.15 >= dst.material.ignition_temp_k)) {
            dst.ignited = true;
            dst.heat_release_rate_kw = std::max(dst.heat_release_rate_kw, 120.0);
            emit_room_bus_event_locked(events::SupportedEventKind::FireChanged, dst.room_id,
                                       "Fire spread ignited adjacent room/floor",
                                       events::EventPriority::Critical, elapsed_s);
        }
    }
}

VirtualEnvironmentStimulus FireDynamicsSimulator::export_to_stimulus(
    const VirtualEnvironmentStimulus& baseline) const {
    std::lock_guard<std::mutex> lk(mutex_);
    VirtualEnvironmentStimulus out = baseline;
    out.environment_tag = kSimulatedEnvironmentTag;

    for (const auto& kv : rooms_) {
        const auto& rm = kv.second;
        auto& stim = out.rooms[rm.room_id];
        stim.room_id = rm.room_id;
        stim.floor_id = rm.floor_id;
        stim.zone_id = rm.zone_id;
        stim.temperature_c = rm.temperature_c;
        stim.smoke_density_ratio = rm.smoke_density_ratio;
        stim.co_ppm = rm.co_ppm;
        stim.co2_ppm = rm.co2_ppm;
        stim.gas_ppm = std::max(stim.gas_ppm, rm.unburned_gas_ppm);
        stim.humidity_pct = rm.humidity_pct;
        stim.pressure_kpa = rm.pressure_kpa;
        stim.heat_flux_kw_m2 = rm.heat_flux_kw_m2;
        stim.flame_present = rm.ignited;
        stim.window_open = rm.window_open;
    }

    for (const auto& p : portals_) {
        if (p.door_id != 0U) {
            out.door_open_states[p.door_id] = p.open;
        }
    }
    return out;
}

HumanHazardInputs FireDynamicsSimulator::export_to_human_hazards(
    const HumanHazardInputs& baseline) const {
    std::lock_guard<std::mutex> lk(mutex_);
    HumanHazardInputs out = baseline;
    out.environment_tag = kSimulatedEnvironmentTag;

    for (const auto& kv : rooms_) {
        const auto& rm = kv.second;
        RoomHazardObservation obs{};
        obs.room_id = rm.room_id;
        obs.has_fire = rm.ignited || rm.flashover_occurred;
        obs.smoke_density_ratio = rm.smoke_density_ratio;
        obs.temperature_c = rm.temperature_c;
        obs.toxic_gas_ppm = std::max(rm.co_ppm, rm.unburned_gas_ppm);
        out.room_hazards[rm.room_id] = obs;
    }
    for (const auto& p : portals_) {
        if (p.door_id != 0U) {
            out.door_open_overrides[p.door_id] = p.open;
        }
    }
    return out;
}

void FireDynamicsSimulator::reset() {
    std::lock_guard<std::mutex> lk(mutex_);
    rooms_ = initial_rooms_;
    portals_ = initial_portals_;
    hvac_ = initial_hvac_;
    delayed_origins_ = initial_delayed_origins_;
    backdraft_events_ = 0U;
    sim_clock_.set_time(time::Timestamp(start_time_ns_, time::ClockDomain::Steady));
}

std::optional<FireDynamicsRoomState> FireDynamicsSimulator::find_room(
    std::uint64_t room_id) const {
    std::lock_guard<std::mutex> lk(mutex_);
    const auto it = rooms_.find(room_id);
    if (it == rooms_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::vector<FireDynamicsRoomState> FireDynamicsSimulator::rooms() const {
    std::lock_guard<std::mutex> lk(mutex_);
    std::vector<FireDynamicsRoomState> out;
    out.reserve(rooms_.size());
    for (const auto& kv : rooms_) {
        out.push_back(kv.second);
    }
    return out;
}

std::vector<FireDynamicsPortal> FireDynamicsSimulator::portals() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return portals_;
}

FireDynamicsHvacState FireDynamicsSimulator::hvac_state() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return hvac_;
}

FireDynamicsMetrics FireDynamicsSimulator::metrics() const {
    std::lock_guard<std::mutex> lk(mutex_);
    FireDynamicsMetrics m{};
    m.total_rooms = rooms_.size();
    m.backdraft_events = backdraft_events_;
    m.bus_published_count = bus_published_count_;
    std::set<std::uint64_t> floors;
    for (const auto& kv : rooms_) {
        const auto& rm = kv.second;
        if (rm.ignited) {
            ++m.burning_rooms;
            floors.insert(rm.floor_id);
        }
        if (rm.flashover_occurred) ++m.flashover_rooms;
        if (rm.sprinkler_active) ++m.sprinklers_active;
        m.total_hrr_kw += rm.heat_release_rate_kw;
        m.max_temperature_c = std::max(m.max_temperature_c, rm.temperature_c);
        m.max_smoke_density_ratio = std::max(m.max_smoke_density_ratio, rm.smoke_density_ratio);
        m.min_visibility_m = std::min(m.min_visibility_m, rm.visibility_m);
        m.max_co_ppm = std::max(m.max_co_ppm, rm.co_ppm);
        m.max_toxicity_index = std::max(m.max_toxicity_index, rm.toxicity_index);
    }
    m.affected_floors = floors.size();
    return m;
}

time::Timestamp FireDynamicsSimulator::simulation_time() const noexcept {
    return sim_clock_.now();
}

double FireDynamicsSimulator::elapsed_seconds() const noexcept {
    const std::uint64_t now_ns = sim_clock_.now().nanoseconds();
    if (now_ns <= start_time_ns_) {
        return 0.0;
    }
    return static_cast<double>(now_ns - start_time_ns_) / 1'000'000'000.0;
}

void FireDynamicsSimulator::emit_room_bus_event_locked(events::SupportedEventKind kind,
                                                       std::uint64_t room_id,
                                                       const std::string& summary,
                                                       events::EventPriority prio,
                                                       double elapsed_s) {
    if (event_bus_ == nullptr) {
        return;
    }
    const std::uint64_t ts_ns =
        start_time_ns_ + static_cast<std::uint64_t>(std::llround(elapsed_s * 1'000'000'000.0));
    events::EventSource src{"firevision.simulation.fire_dynamics", id_, room_id};
    events::BusEvent ev = events::make_bus_event(
        kind, std::move(src), time::Timestamp(ts_ns, time::ClockDomain::Steady), prio, summary,
        room_id);
    ev.metadata.attributes.emplace_back("environment", kSimulatedEnvironmentTag);
    if (event_bus_->publish_event(std::move(ev)).accepted) {
        ++bus_published_count_;
    }
}

} // namespace firevision::simulation
