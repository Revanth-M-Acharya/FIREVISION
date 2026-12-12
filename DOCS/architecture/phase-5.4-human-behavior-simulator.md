# Phase 5.4 — Human Behaviour Simulator (`shared/simulation/humans/`)

**Subphase:** 5.4 (Human Behaviour Simulator)  
**Primary Headers:** [human_behavior_types.hpp](../../shared/simulation/include/firevision/simulation/humans/human_behavior_types.hpp), [human_behavior_simulator.hpp](../../shared/simulation/include/firevision/simulation/humans/human_behavior_simulator.hpp), [simulation.hpp](../../shared/simulation/include/firevision/simulation/simulation.hpp)  
**Sources:** [human_behavior_types.cpp](../../shared/simulation/src/humans/human_behavior_types.cpp), [human_behavior_simulator.cpp](../../shared/simulation/src/humans/human_behavior_simulator.cpp)

## 1. Architecture & Boundary Discipline

Phase 5.4 simulates deterministic occupant and responder movement, evasion, crowd formation, doorway/stairway congestion, helper escorting, and synthetic search/rescue behaviors inside [shared/simulation/](../../shared/simulation/CMakeLists.txt):

- **Zero Phase 6 Mission Coupling:** Firefighters follow purely synthetic procedural search patterns (`FirefighterSearchPattern`, `RescueBehaviour`) or remain in `Staging`/`Waiting` — zero external mission dispatching or operational assignment logic.
- **Zero Digital Twin & Hardware Coupling:** Zero includes/links to `shared/digital_twin/` and zero physical hardware dependencies.

## 2. Supported Roles (8) & Behaviours (16)

- **All 8 Person Roles (`sensors::TrackedPersonRole`):** `People` (general occupants), `Firefighter`, `Visitor`, `Disabled`, `Child`, `Patient`, `Security`, `Maintenance`.
- **All 16 Behaviours (`HumanBehaviorKind`):**
  `Walking`, `Running`, `Searching`, `Waiting`, `Helping`, `Panic`, `Confusion`, `FollowingCrowd`, `AvoidingFire`, `AvoidingSmoke`, `DoorCongestion`, `StairCongestion`, `CrowdFormation`, `FirefighterSearchPattern`, `RescueBehaviour`, and `VictimAssistance`.

## 3. Navigation, Congestion & Closed-Loop Interfaces

- **`build_topology_from_facility(const ScenarioFacilitySnapshot&)`:** Generates horizontal floor corridor graphs, stairwell vertical links, and exit portals from Phase 5.1 snapshots.
- **`hazards_from_world_effects(const SimulationWorldEffectsSnapshot&)`:** Translates Phase 5.2 fires, smoke, gas, door closures, collapsed occupants, and mayday alerts into `HumanHazardInputs`.
- **`HumanBehaviorSimulator::step(...)`:** Evaluates hazard damage, panic escalation, fire/smoke shortest-safe-path BFS routing, alternate-branch `Searching`, deterministic `Confusion` in smoke, doorway throughput budgeting (`door_flow_rate_per_s`), stairwell congestion caps, `Security`/`Maintenance` `Helping` pairing, and responder `FirefighterSearchPattern` / `RescueBehaviour`.
- **`export_to_stimulus(...)` & EventBus Bridge:** Outputs real-time room occupant counts, motion intensities, radar target counts, and firefighter SCBA/heart-rate telemetry directly into Phase 5.3 `VirtualEnvironmentStimulus`, plus optional `OccupantMoved`/`FirefighterMoved` emissions on `events::EventBus`.
