# Phase 5.5 — Fire Dynamics Simulator (`shared/simulation/physics/`)

**Subphase:** 5.5 (Fire Dynamics Simulator)  
**Primary Headers:** [fire_dynamics_types.hpp](../../shared/simulation/include/firevision/simulation/physics/fire_dynamics_types.hpp), [fire_dynamics_simulator.hpp](../../shared/simulation/include/firevision/simulation/physics/fire_dynamics_simulator.hpp), [simulation.hpp](../../shared/simulation/include/firevision/simulation/simulation.hpp)  
**Sources:** [fire_dynamics_types.cpp](../../shared/simulation/src/physics/fire_dynamics_types.cpp), [fire_dynamics_simulator.cpp](../../shared/simulation/src/physics/fire_dynamics_simulator.cpp)

## 1. Architecture & Scope Discipline

Phase 5.5 provides a fast, deterministic zone-compartment thermal, smoke, gas, ventilation, suppression, and fire-spread engine inside [shared/simulation/](../../shared/simulation/CMakeLists.txt):

- **Fast Deterministic Physics (Not CFD / Not FDS):** Sub-steps compartments at `<= 0.5 s` intervals in `O(rooms + portals)` time with deterministic evolution and zero stochastic divergence.
- **Zero Digital Twin, Mission, or Hardware Coupling:** Reuses `sensors::FireMaterialClass` & `sensors::default_material_profile()` from `shared/sensors` downward, with zero `shared/digital_twin/`, Phase 6 Mission Engine, or physical hardware references.

## 2. Modelled Physical Phenomena

- **Thermal Growth & Material Burning:** Uses material fuel loads, `growth_alpha_kw_per_s2`, peak HRR/m², soot yield, CO yield, and flame spread multipliers across `NonCombustible`, `FireRetardant`, `StandardCommercial`, `HighFuelLoad`, and `HazardousFuel`.
- **Smoke, Visibility, CO, CO₂ & Toxicity:** Produces soot-yield smoke opacity `[0..1]`, optical visibility `[0.2..30.0] m`, incomplete-combustion CO (`ppm`), CO₂ (`ppm`), humidity, and cumulative toxicity index.
- **Flashover & Backdraft:**
  - *Flashover:* rapid HRR surge when compartment temperature crosses `material.flashover_temp_k` under sufficient oxygen.
  - *Backdraft:* accumulates `unburned_gas_ppm` and `backdraft_risk` in hot, oxygen-depleted sealed compartments and detonates an overpressure/temperature spike when rapid door/window ventilation inflow occurs.
- **Suppression, Doors, Windows & HVAC Effects:** Supports auto-activating thermal sprinklers (`~68 C`), manual/water-leakage knockdown, closed-door containment, window venting, and HVAC forced airflow with automatic smoke damper closure (`smoke_dampers_closed`).
- **Adjacent Room Ignition & Floor Spread:** Conductive/convective doorway transport and buoyant vertical stack transport ignite adjacent rooms (`ignite` on `ignition_temp_k`) and upper floors (`is_vertical_shaft`).

## 3. Closed-Loop Pipeline Integration

- **Inputs:** `init_from_scenario(ScenarioDefinition, ScenarioFacilitySnapshot)` plus Phase 5.2 `SimulationWorldEffectsSnapshot` (`FireStarts`, `Flashover`, `Explosion`, `WaterLeakage`, `GasRelease`, `DoorCloses`/`DoorOpens`, `PowerFailure`, `ManualOverride`).
- **Outputs:** `export_to_stimulus()` feeding Phase 5.3 `VirtualSensorSimulator`, `export_to_human_hazards()` feeding Phase 5.4 `HumanBehaviorSimulator`, and optional `events::EventBus` notifications (`FireChanged`, `SmokeChanged`, `HazardChanged`, `EnvironmentChanged` tagged `environment=SIMULATED`).
