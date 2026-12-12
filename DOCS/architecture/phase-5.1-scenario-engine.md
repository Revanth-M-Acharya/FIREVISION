# Phase 5.1 — Deterministic Scenario Engine (`shared/simulation/scenario/`)

**Subphase:** 5.1 (Scenario Engine — Architecture-Corrected Boundary)  
**Primary Headers:** [simulation.hpp](../../shared/simulation/include/firevision/simulation/simulation.hpp), [simulation_types.hpp](../../shared/simulation/include/firevision/simulation/simulation_types.hpp), [scenario_types.hpp](../../shared/simulation/include/firevision/simulation/scenario/scenario_types.hpp), [scenario_engine.hpp](../../shared/simulation/include/firevision/simulation/scenario/scenario_engine.hpp)  
**Sources:** [scenario_types.cpp](../../shared/simulation/src/scenario/scenario_types.cpp), [scenario_engine.cpp](../../shared/simulation/src/scenario/scenario_engine.cpp)

## 1. Architecture & Boundary Discipline

Phase 5.1 implements deterministic scenario definitions, the 16-archetype preset catalog, schema/domain validation, `"FVSM"` binary & JSON serialization, renderer-agnostic canonical facility snapshots, and single-owner scenario lifecycle management inside [shared/simulation/](../../shared/simulation/CMakeLists.txt), aligned with [phase-5-architecture-plan.md](phase-5-architecture-plan.md).

- **Deterministic Time & Seeds:** Built exclusively on `time::SimulationClock` (`domain::ClockId::Simulation`) and caller-supplied `seed`.
- **Mandatory Synthetic Provenance:** `ScenarioValidator` rejects any scenario whose `environment_tag` is not `"SIMULATED"`. Every `ScenarioFacilitySnapshot` emitted by `ScenarioEngine::build_facility_snapshot()` is stamped with `environment_tag = "SIMULATED"`.
- **Zero Visualization Coupling:** `shared/simulation/` does **not** include any header from `shared/digital_twin/` or link against `firevision_digital_twin`. Geometry projection (`MeshBuilder`, `BuildingGeometryInput`, `BuildingRenderer`) happens strictly downstream in Phase 4 (`shared/digital_twin` + `qnx/building-state`).
- **Zero Mission Engine Coupling:** Firefighter spawns carry `SimulatedResponderBehavior` (`Idle`, `Staging`, `Patrol`, `Advancing`, `Searching`, `Retreating`, `Exiting`) rather than Phase 6 `FirefighterMissionStatus`.

## 2. Class & Module Design

- **Scenario Data Model ([scenario_types.hpp](../../shared/simulation/include/firevision/simulation/scenario/scenario_types.hpp)):**
  - `ScenarioDefinition`: captures `ScenarioBuildingConfig`, `start_time_ns`, `fire_origins` (`FireOriginSpec`), `weather` (`ScenarioWeatherSpec`), `hvac` (`ScenarioHvacSpec`), `occupants` (`ScenarioOccupantSpawn` across all 8 tracked roles), `firefighters` (`ScenarioFirefighterSpawn` using `SimulatedResponderBehavior`), `sensors` (`ScenarioSensorSpec`), `evaluation_criteria` (`ScenarioEvaluationCriterion`), `timeline` (`ScenarioTimelineMilestone`), `success_conditions` & `failure_conditions` (`ScenarioConditionRule`). Out-of-line copy constructors/assignments are provided on all vector-holding structs to preserve clean GCC 12 QNX `-Werror=alloc-size-larger-than` behavior.
  - `ScenarioFacilitySnapshot`: renderer-agnostic canonical facility snapshot containing `ScenarioFloorDesc`, `ScenarioRoomDesc`, `ScenarioExitDesc`, `ScenarioStairDesc`, `ScenarioElevatorDesc`, `sensors`, `initial_occupants`, and `initial_firefighters` to feed downstream BSM (`WorldStateManager`) ingestion without referencing rendering primitives.
  - `ScenarioOutcomeEvaluation` & `ScenarioOutcomeInputs`: evaluates simulation metrics (`CasualtiesCount`, `FireGrowthRoomsCount`, `CompletedCriteriaCount`, `completion_ratio`, `scenario_score`) and execution state (`Running`, `Succeeded`, `Failed`) purely from condition rules.
- **Scenario Catalog (`ScenarioCatalog`):**
  - Deterministically constructs all 16 archetypes (`KitchenFire`, `OfficeFire`, `ElectricalFire`, `BasementFire`, `TransformerExplosion`, `GasLeak`, `ChemicalLeak`, `MultiFloorFire`, `Flashover`, `Backdraft`, `NightShift`, `SchoolEvacuation`, `HospitalEvacuation`, `IndustrialAccident`, `EarthquakeAndFire`, `CustomScenario`).
- **Scenario Validation & Codecs ([scenario_engine.hpp](../../shared/simulation/include/firevision/simulation/scenario/scenario_engine.hpp)):**
  - `ScenarioValidator`: verifies version compatibility, `"SIMULATED"` tag, dimensions, non-decreasing timeline timestamps, weather bounds, and SCBA/health invariants.
  - `ScenarioCodec`: `"FVSM"` little-endian binary codec with FNV-1a integrity verification plus structured JSON serialization (`ScenarioCodec::to_json`).
- **ScenarioEngine:**
  - Single-owner, non-copyable (`mutex_`-guarded) manager driving deterministic `time::SimulationClock` stepping, simulation metric evaluation, and `build_facility_snapshot()`.
