# Phase 5.1 Architecture — Scenario Engine (`ScenarioEngine`, `ScenarioCatalog`, `ScenarioValidator`, `ScenarioCodec`)

## 1. Scope & Architectural Alignment

Phase 5.1 implements the deterministic scenario definitions, 16-archetype preset catalog, schema/domain validator, `"FVSM"` binary & JSON codecs, and single-owner scenario lifecycle manager inside [shared/simulation/](../../shared/simulation/CMakeLists.txt), extending [phase-5-architecture-plan.md](phase-5-architecture-plan.md).

- **Layer Placement:** `firevision_simulation` sits cleanly above `firevision_digital_twin` and `firevision_sensors` (`Units -> Geometry -> Domain -> Shared -> Sensors -> Digital Twin -> Simulation -> QNX Services`) with zero reverse dependencies on `qnx/*`, `gateway/*`, or `frontend/*`.
- **Mandatory Provenance:** `ScenarioValidator` rejects any scenario whose `environment_tag` is not `"SIMULATED"`. All generated `BuildingGeometryInput` rooms carry `digital_twin::EpistemicVisualStatus::Simulated`.

## 2. Public Interfaces & Capabilities

- **Scenario Data Model ([scenario_types.hpp](../../shared/simulation/include/firevision/simulation/scenario/scenario_types.hpp)):**
  - Captures `ScenarioBuildingConfig`, `StartTime` (`start_time_ns`), `FireOriginSpec`, `ScenarioWeatherSpec`, `ScenarioHvacSpec`, `ScenarioOccupantSpawn` (supporting all 8 tracked roles), `ScenarioFirefighterSpawn`, `ScenarioSensorSpec`, `ScenarioObjectiveSpec`, `ScenarioTimelineMilestone`, `ScenarioConditionRule` (`success_conditions` & `failure_conditions`), and out-of-line copy constructors/assignments on all vector-holding structs.
- **16 Scenario Archetypes (`ScenarioCatalog::create_preset`):**
  - `KitchenFire`, `OfficeFire`, `ElectricalFire`, `BasementFire`, `TransformerExplosion`, `GasLeak`, `ChemicalLeak`, `MultiFloorFire`, `Flashover`, `Backdraft`, `NightShift`, `SchoolEvacuation`, `HospitalEvacuation`, `IndustrialAccident`, `EarthquakePlusFire`, and `Custom`.
- **Scenario Validation & Persistence ([scenario_engine.hpp](../../shared/simulation/include/firevision/simulation/scenario/scenario_engine.hpp)):**
  - `ScenarioValidator::validate` validates IDs, `"SIMULATED"` provenance tag, building dimensions, humidity `[0, 100]%`, SCBA `[0, 350] bar`, and monotonic non-negative timeline milestones.
  - `ScenarioCodec` implements `"FVSM"` (`0x4656534DU`) FNV-1a checksummed binary serialization/file persistence and JSON export.
- **ScenarioEngine:** Single-owner, non-copyable (`mutex_`-guarded) manager driving deterministic `time::SimulationClock` progression, rule-based outcome evaluation (`Running` / `Succeeded` / `Failed`), and Digital Twin geometry projection (`build_active_building_geometry()`).
