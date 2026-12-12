# Phase 5.1 Architecture Correction & Boundary Cleanup Report

## 1. Objective

Resolve Phase 5.1 boundary and scope leaks before starting Phase 5.2 so `shared/simulation/` strictly remains a renderer-agnostic, mission-agnostic, software-only synthetic emergency producer aligned with Phases 0–10.

## 2. Files Modified

- [shared/simulation/CMakeLists.txt](../../shared/simulation/CMakeLists.txt) — Removed `firevision_digital_twin` from `target_link_libraries`; `firevision_simulation` now links only `firevision_sensors` and lower foundational `shared/` targets.
- [shared/simulation/README.md](../../shared/simulation/README.md) — Updated dependency documentation to explicitly ban `shared/digital_twin` rendering types and hardware drivers.
- [shared/simulation/include/firevision/simulation/scenario/scenario_types.hpp](../../shared/simulation/include/firevision/simulation/scenario/scenario_types.hpp) & [src/scenario/scenario_types.cpp](../../shared/simulation/src/scenario/scenario_types.cpp):
  - Replaced Phase 6 `FirefighterMissionStatus` with `SimulatedResponderBehavior` (`Idle`, `Staging`, `Patrol`, `Advancing`, `Searching`, `Retreating`, `Exiting`).
  - Added canonical, renderer-agnostic `ScenarioFacilitySnapshot` (`ScenarioFloorDesc`, `ScenarioRoomDesc`, `ScenarioExitDesc`, `ScenarioStairDesc`, `ScenarioElevatorDesc`, `sensors`, `initial_occupants`, `initial_firefighters`) with out-of-line copy constructor/assignment for QNX GCC 12 `-Werror=alloc-size-larger-than` safety.
  - Renamed `ScenarioObjectiveSpec` / `completed_objectives` / `CompletedObjectivesCount` to `ScenarioEvaluationCriterion` / `evaluation_criteria` / `CompletedCriteriaCount`, and added `CasualtiesCount`, `FireGrowthRoomsCount`, `completion_ratio`, and `scenario_score`.
- [shared/simulation/include/firevision/simulation/scenario/scenario_engine.hpp](../../shared/simulation/include/firevision/simulation/scenario/scenario_engine.hpp) & [src/scenario/scenario_engine.cpp](../../shared/simulation/src/scenario/scenario_engine.cpp):
  - Removed `<firevision/digital_twin/...>` include completely.
  - Replaced `build_active_building_geometry()` (`BuildingGeometryInput`) with `ScenarioEngine::build_facility_snapshot()` returning `core::Result<ScenarioFacilitySnapshot>`.
  - Updated `ScenarioCatalog`, `ScenarioValidator`, `ScenarioCodec` (`"FVSM"` binary & JSON), and `ScenarioEngine::evaluate_outcomes()`.
- [tests/unit/CMakeLists.txt](../../tests/unit/CMakeLists.txt) & [tests/unit/phase5_1_scenario_engine_test.cpp](../../tests/unit/phase5_1_scenario_engine_test.cpp) — Removed `firevision_digital_twin` link/header dependency and verified `ScenarioFacilitySnapshot`, `SimulatedResponderBehavior::Staging`, `evaluation_criteria`, `completion_ratio`, `scenario_score`, and TSan concurrency.
- [DOCS/architecture/phase-5-architecture-plan.md](../architecture/phase-5-architecture-plan.md), [DOCS/architecture/phase-5.1-scenario-engine.md](../architecture/phase-5.1-scenario-engine.md), [DOCS/verification/phase-5.1-completion.md](phase-5.1-completion.md) — Updated compile-time vs. runtime flow diagrams and Phase 5.1 specification/completion records.

## 3. Compile-Time Dependency Hierarchy vs. Runtime Data Flow

### Compile-Time Layer Hierarchy (Build Ordering)

`Units -> Geometry -> Domain -> Core/Shared -> Sensors -> Digital Twin -> Simulation -> Mission Engine -> Gateway -> Frontend`

- Preserved in root [CMakeLists.txt](../../CMakeLists.txt) (`add_subdirectory(shared/digital_twin)` followed by `add_subdirectory(shared/simulation)`), with zero cyclic dependencies.
- Within this hierarchy, `shared/simulation/` is additionally constrained to link only downward to `shared/sensors` and foundational `shared/` targets — zero compile-time includes or link dependencies on `shared/digital_twin` rendering types (`BuildingRenderer`, `BuildingGeometryInput`, `MeshBuilder`, `Camera`, `SceneGraph`, `RenderSnapshot`).

### Runtime Data Flow (Execution Pipeline)

`Simulation -> Building State Engine -> Sensor Intelligence (Sensor Framework -> Sensor Fusion -> Prediction -> Hazard Engine -> Risk Engine -> Decision Engine) -> Digital Twin -> Mission Engine -> Frontend`

- Simulation generates canonical synthetic facility descriptions (`ScenarioFacilitySnapshot`), events, and virtual sensor readings that enter strictly through the Building State Engine (`WorldStateManager`).
- Digital Twin remains downstream of Building State & AI Intelligence; Mission Engine (Phase 6) consumes world state and AI outputs; Frontend (Phase 7) renders downstream outputs without owning simulation or AI logic.

## 4. Reasoning & Boundary Guarantees

1. **Renderer-Agnostic Simulation:** Keeping `BuildingGeometryInput` / `MeshBuilder` / `SceneGraph` out of `shared/simulation/` ensures the scenario engine can execute headless stress simulations without coupling to rendering formats or camera/mesh changes.
2. **Operational Separation (Phase 5 vs. Phase 6):** Replacing `FirefighterMissionStatus` and `ScenarioObjectiveSpec` with `SimulatedResponderBehavior` and `ScenarioEvaluationCriterion` prevents naming collisions and keeps mission planning/dispatch cleanly isolated in Phase 6.
3. **Zero Hardware Coupling Verified:** Word-boundary scan across `shared/simulation/` confirmed zero references to `esp32`, `mqtt`, `gpio`, `serial`, `udev`, `libusb`, `BuildingRenderer`, `BuildingGeometryInput`, `MeshBuilder`, `RenderSnapshot`, `SceneGraph`, or `FirefighterMissionStatus` in any C++/CMake file (only explicit negative policy statements in `README.md`).

## 5. Verification Results (Observed After Final Code Edits)

- **Clang Static Analyzer (`clang++ --analyze` on `shared/simulation/src/**/*.cpp`):** `2/2` TUs clean (`0` warnings).
- **C++17 Release Build (`-std=c++17 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`, `FIREVISION_TARGET_QNX=0`):**
  - `94/94` library TUs compiled cleanly.
  - `5/5` QNX service executables built cleanly.
- **Unit & Integration Test Suite:** `50/50` tests passed (`phase5_1_scenario_engine_test` verified 16 presets, `"FVSM"` binary & JSON codecs, validator rejection, `build_facility_snapshot()`, `SimulatedResponderBehavior::Staging`, outcome scoring, and concurrent access).
- **Sanitizers & Memory Check (`C++20`, `shared/digital_twin` headers excluded from include path):**
  - `ASan+UBSan`: `phase5_1_scenario_engine_test` **PASSED**.
  - `TSan`: `phase5_1_scenario_engine_test` **PASSED**.
  - macOS `leaks --atExit`: `0 leaks for 0 total leaked bytes.`
- **Phase 0 Policy & Link Gate (`./tools/verify-phase0.sh`):** `[1/5]`–`[4/5]` **PASSED** (`[5/5]` QNX SDP 8.0 toolchain unavailable on macOS host).
- **Fresh-Clone Check (`./qnx/momentics/verify-fresh-clone.sh`):** Verified after git commit on `main`.
- **Open Host Gates:** `qcc`/`q++` live QNX SDP 8.0 cross-compilation, `clang-tidy`, `cppcheck` (not installed on this macOS host).
