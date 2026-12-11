# Phase 3.9 — AI Decision Engine

Status: **Implemented and Locally Verified (Host C++17 & C++20 ASan+UBSan+TSan)**
Target Platform: **QNX Neutrino SDP 8.0 / C++17 (QCC 12.2.0 baseline) & C++20**
Verification Summary: See [phase-3.9-completion.md](../verification/phase-3.9-completion.md)

---

## 1. Architecture Plan

Phase 3.9 delivers the **AI Decision Engine** inside the frozen layered architecture (`Units -> Geometry -> Domain -> Shared -> Services -> Applications`) without cyclic dependencies:

- `shared/sensors` provides the topology navigation graph primitives, route evaluation engine, evacuation planner, fire/utility isolation recommender, dynamic replan detector, tactical mission allocator, `"FVAD"` (`0x46564144U`) binary codec, and `AiDecisionEngine` (`ai_decision_types.*`, `ai_decision_engine.*`).
- `AiDecisionEngine` acts as a multi-input subscriber fusing upstream Phases 3.4–3.8 outputs (`IFirePredictionSink`, `IOccupancyIntelligenceSink`, `IHazardEngineSink`, `IAiRiskAssessmentSink`, `IFirefighterTwinSink`) to compute a coherent `BuildingDecisionPlan` containing Best Routes, Safe Routes, Blocked Routes, Evacuation Plans, Isolation Directives, Resource Allocations/Shortfalls, Mission Assignments, and Replan Events.
- `qnx/building-state` supplies `BsmAiDecisionBridge` (`IAiDecisionSink`), which seeds `DecisionGraphNode` and `DecisionGraphEdge` topology directly from `StaticBuildingDigitalModel` and reflects blocked passages (`DoorDynamicStatus::Blocked`) and fire-barrier isolation states (`DoorDynamicStatus::Closed`) into `WorldStateManager` without putting mission logic inside Building State Management.

```mermaid
flowchart LR
    F["FirePrediction (3.4)"] --> E[AiDecisionEngine]
    O["Occupancy (3.5)"] --> E
    H["HazardEngine (3.6)"] --> E
    R["AiRiskEngine (3.7)"] --> E
    T["FirefighterTwin (3.8)"] --> E
    E --> P[BuildingDecisionPlan]
    P --> C["AiDecisionBinaryCodec<br/>(0x46564144 FVAD + JSON)"]
    P --> B[BsmAiDecisionBridge]
    B --> W["WorldStateManager<br/>(Door Blocked / Closed)"]
```

---

## 2. Folder Layout & File Manifest

| Layer | File | Responsibility |
| :--- | :--- | :--- |
| Shared (`shared/sensors`) | [ai_decision_types.hpp](../../shared/sensors/include/firevision/sensors/ai_decision_types.hpp) | Graph types, `RouteProfile`, `BlockedRouteReport`, `EvacuationPlanItem`, `IsolationDirective`, `ReplanEvent`, `DecisionMissionAssignment`, `BuildingDecisionPlan`, `IAiDecisionSink`, `AiDecisionBinaryCodec` (`"FVAD"`) |
| Shared (`shared/sensors`) | [ai_decision_types.cpp](../../shared/sensors/src/ai_decision_types.cpp) | Out-of-line vector-copy constructors, FNV-1a checksummed binary serialization/deserialization, JSON summary exporter |
| Shared (`shared/sensors`) | [ai_decision_engine.hpp](../../shared/sensors/include/firevision/sensors/ai_decision_engine.hpp) | `AiDecisionEngine` and RAII `ScopedAiDecisionSink` |
| Shared (`shared/sensors`) | [ai_decision_engine.cpp](../../shared/sensors/src/ai_decision_engine.cpp) | Multi-profile Dijkstra router (`FastestDirect` / `SafestMinHazard` / `FirefighterTactical`), hard-block detector, containment isolation rules, SCBA margin guard, RIT rescue & dynamic replanner |
| Shared (`shared/sensors`) | [sensors.hpp](../../shared/sensors/include/firevision/sensors/sensors.hpp) | Umbrella header exposing Phase 3.9 contracts |
| Shared (`shared/sensors`) | [CMakeLists.txt](../../shared/sensors/CMakeLists.txt) | Registers Phase 3.9 sources in `firevision_sensors` |
| QNX Service (`qnx/building-state`) | [bsm_ai_decision_bridge.hpp](../../qnx/building-state/include/firevision/building_state/bsm_ai_decision_bridge.hpp) | `BsmAiDecisionBridge` (`IAiDecisionSink`) |
| QNX Service (`qnx/building-state`) | [bsm_ai_decision_bridge.cpp](../../qnx/building-state/src/bsm_ai_decision_bridge.cpp) | Seeds topology from `StaticBuildingDigitalModel` and mirrors blocked/isolated doors into `WorldStateManager` |
| QNX Service (`qnx/building-state`) | [CMakeLists.txt](../../qnx/building-state/CMakeLists.txt) | Registers `bsm_ai_decision_bridge.cpp` in `firevision_building_state_lib` |
| Tests (`tests/unit`) | [phase3_9_ai_decision_engine_test.cpp](../../tests/unit/phase3_9_ai_decision_engine_test.cpp) | Deterministic unit, dynamic replanning, SCBA/RIT override, BSM integration, `"FVAD"` codec, and 4-thread concurrency verification |
| Tests (`tests/unit`) | [CMakeLists.txt](../../tests/unit/CMakeLists.txt) | Registers `phase3_9_ai_decision_engine_test` in unit build and `ctest` |

---

## 3. Core Capabilities & Routing Profiles

### Route Profiles (`RouteProfile`)

1. **Best Route (`FastestDirect`):** Minimizes physical travel time across passable paths while enforcing hard blocks (manual block, collapse risk, explosion risk, unsurvivable thermal/smoke state, imminent fire arrival).
2. **Safe Route (`SafestMinHazard`):** Heavily weights segment hazard exposure and penalizes tight fire-arrival margins (`min_fire_margin_s`), selecting longer smoke-free detours and fire-rated barriers over short hazardous corridors.
3. **Firefighter Tactical Route (`FirefighterTactical`):** Allows PPE-protected transit up to firefighter thermal/SCBA thresholds while guaranteeing computed round-trip & withdrawal margins (`estimated_scba_margin_s`).

### Dynamic Replanning (`ReplanTriggerReason`)

```mermaid
stateDiagram-v2
    [*] --> BaselinePlan : evaluate_locked()
    BaselinePlan --> BaselinePlan : Nominal Telemetry Update
    BaselinePlan --> ReplanRevision : BlockedRouteDetected / FireSpreadAccelerated
    BaselinePlan --> ReplanRevision : OccupantStalledOrTrapped
    BaselinePlan --> ReplanRevision : FirefighterMaydayOrLowAir / RiskEscalation
    ReplanRevision --> BaselinePlan : Recompute Routes, RIT & Withdrawals
```

- Every transition that invalidates a previously passable safe route, detects newly trapped occupants, escalates building threat tier, or forces a `TacticalWithdraw` / Mayday RIT dispatch increments `plan_revision` and appends a structured `ReplanEvent` to `replan_history`.

---

## 4. Isolation, Evacuation & Firefighter Safety Guard

- **Containment Isolation (`IsolationDirective`):** Recommends closing rated `FireBarrierDoor` links separating high-smoke/heat spaces from cleaner neighbors and tripping `ElectricalBreaker` / `GasShutoffValve` / `HvacSmokeDamper` actuators when electrical or explosion thresholds are crossed.
- **Evacuation Prioritization (`EvacuationPlanItem`):** Sorts occupied rooms by urgency, pairs both `best_route` and `safe_route`, and flags `requires_assisted_rescue` when egress is blocked or trapped/vulnerable occupants exist.
- **SCBA Reserve & Mayday Override (`DecisionMissionAssignment`):** Computes withdrawal route + SCBA margin per firefighter. Any Mayday/PASS trigger, turnout limit warning, or SCBA shortfall overrides active work to `MissionOrderKind::TacticalWithdraw` (`AbortedSafetyOverride`) and tasks an available unit to `RapidInterventionMayday` (RIT).

---

## 5. Thread Safety, Memory & Performance Analysis

- **Single-Owner Thread Safety:** `AiDecisionEngine` serializes topology mutations and state fusion under `std::mutex`, dispatches sink notifications (`notify_sinks`) strictly with value copies outside the lock, and uses RAII `ScopedAiDecisionSink` to prevent dangling observer callbacks.
- **Data Race Verification:** Passed Clang ThreadSanitizer across 4 concurrent worker threads injecting 200 hazard updates with zero data races (`avg_latency_ns=88274.4` instrumented under TSan).
- **Host C++17 Release Latency:** Benchmarked **6,148.9 ns (~6.15 us)** mean decision-plan recomputation time across 200 plans and 800 routes on `synthetic_building_v1.json`.
