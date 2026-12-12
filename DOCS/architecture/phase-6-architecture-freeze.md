# FireVision — Phase 6 Architecture Freeze & Implementation Blueprint
## `shared/mission/` — Software-Only Tactical Mission Engine

**Status:** ARCHITECTURE FROZEN (Pre-Implementation Blueprint)  
**Target Platform:** QNX Neutrino SDP 8.0 / C++17 (`C++20` Sanitizer-Clean)  
**Prerequisites Completed & Frozen:** Phase 0 (Foundation), Phase 1 (QNX Core), Phase 2 (Building State Engine), Phase 3 (Sensor Intelligence), Phase 4 (Digital Twin), Phase 5 (Simulation & Scenario Engine)  
**Reference Contracts:** [06-overall-system-architecture.md](../06-overall-system-architecture.md), [10-dynamic-mission-graph.md](../10-dynamic-mission-graph.md), [thread-ownership.md](thread-ownership.md), [phase-5-architecture-plan.md](phase-5-architecture-plan.md)

---

## 1. Fundamental Principles & Non-Negotiable Boundaries

1. **Software-Only Decision Support:** `shared/mission/` is a pure tactical intelligence & planning library. It generates mission graphs, prioritized rescue queues, responder assignments, safe routes, replan diffs, and operator command recommendations. It NEVER controls physical hardware, actuators, ESP32 nodes, MQTT brokers, cameras, serial ports, GPIO, or networking sockets.
2. **Phases 0–5 Remain Untouched & Frozen:** Phase 6 must NOT rewrite, bypass, or break any Phase 0–5 library or API. All Phase 0–5 entities remain canonical:
   - `domain::ids::{BuildingId, FloorId, RoomId, ZoneId, ExitId, OccupantId, FirefighterId, MissionId, CommanderId, HazardId}` (`shared/domain`)
   - `sensors::{TrackedPersonRole, FireMaterialClass, RoomHazardAssessment, FirefighterTwinState, FirefighterMissionStatus, RouteRecommendation, RouteStep, DecisionGraphNode, DecisionGraphEdge}` (`shared/sensors`)
   - `digital_twin::RenderSnapshot` / `digital_twin::DashboardSnapshot` (`shared/digital_twin` — optional read-only adapter)
   - `simulation::{SimulationWorldUpdatePacket, ScenarioFacilitySnapshot}` (`shared/simulation`)
   - `core::{Status, Result, kIsSingleOwnerNonCopyable}`, `events::EventBus`, `time::{Timestamp, Duration, SimulationClock, TimeProvider}`, `serialization::Serializable`
3. **Hard Prohibition List (FORBIDDEN in `shared/mission/`):**
   - No frontend, React, Three.js, REST API, FastAPI, Python, MQTT, ESP32, cameras, hardware drivers, physical sensors, GPIO, serial, USB, or networking logic.
   - No blocking UI loops or multi-second heap stalls (`100` mission updates/sec target for `60 FPS` UI headroom).

---

## 2. Dependency Hierarchy & Folder Layout

### 2.1 Strict Unidirectional Compile-Time Chain

`shared/mission/` slots immediately below `qnx/` and strictly above `shared/simulation/` (preserving the acyclic bottom-up dependency order in root [CMakeLists.txt](../../CMakeLists.txt)):

```mermaid
flowchart TB
  Front["frontend/ (Phase 7)"]
  GW["gateway/"]
  QNX["qnx/ Services"]
  Mission["shared/mission (Phase 6 — firevision_mission)"]
  Sim["shared/simulation (Phase 5 — firevision_simulation)"]
  Twin["shared/digital_twin (Phase 4 — firevision_digital_twin)"]
  Sens["shared/sensors (Phase 3 — firevision_sensors)"]
  Shared["shared/{core,time,events,serialization,interfaces,validation,logger,spatial,graph}"]
  Dom["shared/domain"]
  Geom["shared/geometry"]
  Units["shared/units"]

  Front --> GW --> QNX --> Mission --> Sim --> Twin --> Sens --> Shared --> Dom --> Geom --> Units
```

**CMake Target Discipline (`shared/mission/CMakeLists.txt`):**
- `firevision_mission` (`STATIC`) links downward only: `firevision_compiler_options`, `firevision_core`, `firevision_logger`, `firevision_domain`, `firevision_geometry`, `firevision_units`, `firevision_spatial`, `firevision_graph`, `firevision_time`, `firevision_events`, `firevision_interfaces`, `firevision_serialization`, `firevision_validation`, `firevision_diagnostics`, `firevision_sensors`, `firevision_simulation`, and read-only view/bridge interfaces if needed (no reverse dependencies into `qnx/`, `gateway/`, or `frontend/`).

### 2.2 Complete Runtime Data Flow Pipeline

```
Phase 2 WorldStateSnapshot ──┐
Phase 3 Sensor/Fusion/AI  ───┼──► MissionIntelligenceInputAdapter ──► VictimPrioritizer (6.2)
Phase 4 Twin/OverlayState ───┤                                           │
Phase 5 SimulationPacket  ───┘                                           ▼
                                                                 SafeRoutePlanner (6.4)
                                                                         │
                                                                         ▼
                                                                 FirefighterAssigner (6.3)
                                                                         │
                                                                         ▼
                                                                 MissionPlanner (6.5)
                                                                         │
                                                                         ▼
                                                       ┌───────► MissionLifecycleManager (6.6)
                                                       │                 │
                                                       │                 ▼
                                               DynamicReplanner (6.7) ◄──┴──► CommandRecommendationEngine (6.8)
                                                       │                             │
                                                       └────────────┬────────────────┘
                                                                    ▼
                                                       MissionTimelineRecorder (6.9)
                                                                    │
                                                                    ▼
                                                       events::EventBus & Immutable MissionSnapshot
                                                       (consumed downstream by QNX Services / Gateway / UI)
```

### 2.3 Canonical Directory Tree (`shared/mission/`)

```text
shared/mission/
├── CMakeLists.txt
├── README.md
├── include/firevision/mission/
│   ├── mission.hpp                           # Umbrella header (exports 6.1–6.10)
│   ├── mission_types.hpp                     # Magic numbers, version constants, limits
│   ├── domain/
│   │   ├── mission_domain_types.hpp          # Phase 6.1 immutable value objects & state contracts
│   │   └── mission_codec.hpp                 # Phase 6.1 FVMN binary & JSON serializers + validator
│   ├── victim/
│   │   ├── victim_types.hpp                  # Phase 6.2 inputs, priority buckets & scores
│   │   └── victim_prioritization_engine.hpp  # Phase 6.2 prioritization & priority queue engine
│   ├── assignment/
│   │   ├── assignment_types.hpp              # Phase 6.3 firefighter capacity, RIT & workload specs
│   │   └── firefighter_assignment_engine.hpp # Phase 6.3 optimal balanced responder assigner
│   ├── routing/
│   │   ├── route_types.hpp                   # Phase 6.4 dynamic risk/time graph & 6 route profiles
│   │   └── safe_route_planner.hpp            # Phase 6.4 A* + Dijkstra risk/time-aware router
│   ├── planner/
│   │   ├── planner_types.hpp                 # Phase 6.5 9 mission categories & DMG DAG nodes/edges
│   │   └── mission_planner.hpp               # Phase 6.5 automated multi-mission DAG generator
│   ├── lifecycle/
│   │   ├── lifecycle_types.hpp               # Phase 6.6 13-state FSM & transition audit records
│   │   └── mission_lifecycle_manager.hpp     # Phase 6.6 timestamped replay-compatible FSM manager
│   ├── replanning/
│   │   ├── replanning_types.hpp              # Phase 6.7 trigger events & structural MissionDiff
│   │   └── dynamic_replanning_engine.hpp     # Phase 6.7 delta-driven incremental replanner
│   ├── recommendations/
│   │   ├── recommendation_types.hpp          # Phase 6.8 11 command recommendation kinds & evidence
│   │   └── command_recommendation_engine.hpp # Phase 6.8 evidence-backed advisory engine
│   ├── timeline/
│   │   ├── timeline_types.hpp                # Phase 6.9 append-only journal & FVMR bundle types
│   │   └── mission_timeline_recorder.hpp     # Phase 6.9 deterministic recorder & replay engine
│   └── verification/
│       ├── mission_benchmark.hpp             # Phase 6.10 1000/100/500 @ 100 Hz perf suite
│       └── mission_verifier.hpp              # Phase 6.10 determinism, invariant & replay harness
└── src/
    ├── domain/mission_domain_types.cpp
    ├── domain/mission_codec.cpp
    ├── victim/victim_prioritization_engine.cpp
    ├── assignment/firefighter_assignment_engine.cpp
    ├── routing/safe_route_planner.cpp
    ├── planner/mission_planner.cpp
    ├── lifecycle/mission_lifecycle_manager.cpp
    ├── replanning/dynamic_replanning_engine.cpp
    ├── recommendations/command_recommendation_engine.cpp
    ├── timeline/mission_timeline_recorder.cpp
    └── verification/
        ├── mission_benchmark.cpp
        └── mission_verifier.cpp
```

---

## 3. Detailed Subphase Design Specifications (`6.1` – `6.10`)

### Phase 6.1 — Mission Domain Model (`domain/`)
All domain types represent immutable value-object snapshots when emitted from stateful engines, implement deterministic equality/comparison operators, carry schema versions (`ContractVersion`), and define explicit out-of-line copy constructors and copy assignment operators on every vector-holding struct to eliminate QNX GCC 12 `-Werror=alloc-size-larger-than` diagnostics. Stateful orchestrators enforce `core::kIsSingleOwnerNonCopyable<T>`.

Canonical types specified in this layer:
- **Identifiers & Enums:**
  - `MissionID` (strongly typed wrapper over `domain::ids::MissionId` with monotonic factory & zero-invalid guard)
  - `MissionStatus` (all 13 lifecycle states: `Created`, `Queued`, `Assigned`, `Accepted`, `Executing`, `Waiting`, `Paused`, `Blocked`, `Replanned`, `Completed`, `Cancelled`, `Failed`, `TimedOut`)
  - `MissionPriority` (`Routine`, `Low`, `Medium`, `High`, `Critical`, `ImmediateLifeSafety`)
  - `MissionKind` (`Search`, `Rescue`, `Suppression`, `Evacuation`, `Medical`, `Containment`, `Isolation`, `Recon`, `Monitor`)
- **Core Records & Value Objects (all 32 mandated abstractions):**
  - `MissionObjective`, `MissionAssignment`, `MissionResult`, `MissionMetadata`, `VictimProfile`, `ResponderProfile`, `MissionZone`, `MissionCheckpoint`, `MissionProgress`, `MissionStatistics`, `MissionConstraints`, `MissionSnapshot` (inherits `serialization::Serializable`), `MissionState`, `MissionCommand`, `MissionRecommendation`, `MissionScore`, `MissionRisk`, `MissionReason`, `MissionTimelineEntry`, `MissionEvent`, `MissionDecision`, `MissionOutcome`, `MissionGraph`, `MissionDependency` (`Requires`, `Blocks`, `Follows`, `Informs`, `ResourceConflict` with acyclic DAG validation), `MissionPlannerState`, `MissionExecutionState`, `MissionHistory`, `MissionRecorderMetadata`, `MissionReplayMetadata`.
- **Serialization & Validation:** `MissionValidator` and `MissionCodec` (`"FVMN"` magic `0x46564D4EU` with FNV-1a checksum and bounded deserialization limits).

---

### Phase 6.2 — Victim Prioritization Engine (`victim/`)
- **Inputs (`VictimPrioritizationInput`):** `VictimProfile` entries aggregated from BSM occupants, Phase 3 `OccupancyIntelligence`/`RoomHazardAssessment`, and Phase 5 `SimulationWorldUpdatePacket`:
  - Occupant location (`floor_id`, `room_id`, `position`), role (`Disabled`, `Child`, `Patient`, `Visitor`, `People`, etc.), movement state, medical severity (`0..1`), environmental exposure (`visibility_m`, `smoke_density`, `temperature_k`, `co_ppm`/`gas_ppm`, `collapse_risk`), distance to nearest safe exit / responder, and route accessibility flag (`reachable`, `trapped`).
- **Scoring & Classification Model (`VictimPriorityTier`):**
  - Output buckets: `Critical`, `High`, `Medium`, `Low`, `AlreadySafe`, `AlreadyRescued`, `Missing`, `Trapped`.
  - Per-victim computed metrics:
    - `danger_index` `[0..1]`: weighted fusion of thermal load, smoke/CO toxicity, collapse risk, and medical strain.
    - `survivability` `[0..1]`: monotonic decay inverse to `danger_index` and estimated tenability remaining time.
    - `estimated_rescue_time_s`: function of shortest passable responder path distance, role mobility, assisted-carry penalty, and floor stair transit penalty.
    - `priority_score` `[0..100]`: deterministic composite combining `danger_index`, `is_vulnerable_role` bonus, `trapped`/`collapsed` urgency, inverse survivability window, and accessibility feasibility.
- **Output (`VictimPriorityQueueResult`):** Deterministically sorted priority queue (tie-breaking on `(priority_tier DESC, priority_score DESC, victim_id ASC)`), per-bucket counts, and computation timing metadata.

---

### Phase 6.3 — Firefighter Assignment Engine (`assignment/`)
- **Inputs:** `ResponderProfile` entries (location room/floor, SCBA pressure `bar` & estimated air remaining seconds, biometric stress / `FirefighterBiometricHealth`, current `MissionOrderKind`/assignment load, equipment loadout booleans: `scba_unit_ok`, `pass_device_armed`, `thermal_imager_ok`, `forcible_entry_tool`), active `HazardZones`, candidate mission requirements, and Phase 6.4 route costs.
- **Solver & Rules (`FirefighterAssignmentEngine`):**
  - Evaluates feasibility filter (rejects Mayday/CriticalIncapacitated/missing required gear/insufficient SCBA turn-back safety reserve `(scba_air_s >= 2.0 * route_time_s + kMinSafetyReserveS)`).
  - Multi-factor deterministic assignment solver minimizing total cost: `w_dist * route_cost + w_load * current_workload_penalty - w_cap * qualification_bonus + w_haz * exposure_cost`.
  - Enforces **anti-overload cap** (`max_concurrent_missions_per_responder`, configurable default `1` active + `1` queued), **workload balancing**, **nearest qualified primary responder**, **designated backup responder** per high-risk mission, and mandatory **RIT (Rapid Intervention Team) standby reserve** (`reserve_rit_count >= 1` whenever interior attack/SAR teams are committed!).

---

### Phase 6.4 — Safe Route Planning Engine (`routing/`)
- **Inputs:** Building static topology graph (`DecisionGraphNode`/`DecisionGraphEdge`), real-time room hazards (`smoke_density`, `temperature_k`, `co_ppm`/`gas_ppm`, `collapse_risk`, `blocked`), fire spread arrival times (`fire_arrival_time_s`), and actor profile (occupant speed vs firefighter PPE tolerance).
- **Algorithms (`SafeRoutePlanner`):**
  - Supports selectable **`AlgorithmKind`**: `AStar` (Euclidean/3D distance admissible heuristic) and `Dijkstra` (multi-goal min-risk / min-time fallback).
  - **Dynamic Time- & Risk-Aware Edge Cost Function:**
    $$\text{cost}(e, t) = d(e) \cdot (1 + \alpha_{\text{smoke}} S + \alpha_{\text{heat}} H + \alpha_{\text{gas}} G + \alpha_{\text{collapse}} C) + \text{arrival\_penalty}(t + \Delta t_{\text{walk}} \ge t_{\text{fire\_arrival}})$$
    Edges with hard structural collapse, closed fire barriers without forcible entry capability, flashover, or `fire_arrival_time <= arrival_time` (for occupants) are pruned/blocked with explicit `RouteBlockCause`.
- **Outputs:** Computes all 6 route classifications on demand in `O((V + E) log V)`:
  `PrimaryRoute`, `BackupRoute` (edge-disjoint / penalty-diversified alternative!), `EmergencyRoute` (fastest refuge/withdrawal), `EvacuationRoute`, `FirefighterRoute`, and `VictimRoute` (assisted egress constraints).

---

### Phase 6.5 — Mission Planner (`planner/`)
- **Inputs:** Victim priority queue (6.2), responder profiles & assignments (6.3), safe routes (6.4), building rooms/zones hazards, active fire/smoke predictions, and Phase 3 AI tactical context.
- **Automated Mission Generation (All 9 Required Types):**
  1. `Search`: sweeps unverified/medium-hazard rooms and occupied floors lacking full confirmation.
  2. `Rescue`: extracts `Critical`/`Trapped`/collapsed victims with primary + backup/RIT coverage.
  3. `Suppression`: interior attack on active fire origin/growth compartments within SCBA/thermal safety bounds.
  4. `Evacuation`: guided mass or vulnerable egress coordination for occupied zones with safe route selection.
  5. `Medical`: stabilization/extraction staging for collapsed/high-medical-strain victims.
  6. `Containment`: boundary cooling & spread blocking on adjacent unignited high-risk rooms.
  7. `Isolation`: closing fire barriers, HVAC smoke dampers, electrical/gas shutoffs (software advisory directives).
  8. `Recon`: thermal/radar scouting of conflicting/low-confidence sensor zones (`Conflicting`/`Stale` states).
  9. `Monitor`: continuous surveillance of low-severity zones, extinguished origins, or staging sectors.
- **Per-Mission Structure:** Each mission node captures `MissionID`, `MissionKind`, `MissionObjective` (goal + evidence target), `AssignedTeam` (primary + backup + RIT links), `MissionPriority`, `Deadline` (`Timestamp`), `MissionRisk` & `MissionScore`, `ExpectedDuration`, and typed `MissionDependency` edges (`Requires`, `Blocks`, `Follows`, `Informs`, `ResourceConflict`) validated via DFS cycle detection matching [10-dynamic-mission-graph.md](../10-dynamic-mission-graph.md).

---

### Phase 6.6 — Mission Lifecycle Manager (`lifecycle/`)
- **Full 13-State Validated FSM:**
  `Created` → `Queued` → `Assigned` → `Accepted` → `Executing` → `Completed`, with governed transitions to/from `Waiting`, `Paused`, `Blocked`, `Replanned`, `Cancelled`, `Failed`, and `TimedOut`.
- **FSM Transition Matrix & Invariants:**
  - Every transition requires `(MissionID, Actor/Component, Reason, Timestamp)` and rejects illegal jumps (e.g., `Completed -> Executing` or unapproved `Created -> Executing` bypassing assignment/acceptance).
  - Critical hazard/route blocks move `Executing`/`Assigned` missions to `Blocked` or `Waiting`, preserving approval metadata while flagging replanning per [10-dynamic-mission-graph.md](../10-dynamic-mission-graph.md).
  - Deadline watchdog checks active missions against `SimulationClock`/`TimeProvider`, moving expired overdue missions cleanly to `TimedOut`.
  - Produces immutable per-mission audit history compatible with replay & timeline recording.

---

### Phase 6.7 — Dynamic Replanning Engine (`replanning/`)
- **Monitored Triggers (`ReplanTriggerKind`):**
  1. `FireSpread` (new room ignition, flashover, accelerated fire arrival margin narrowing)
  2. `VictimMoved` (victim changes room, collapses, rescues completed, new occupant discovered)
  3. `FirefighterUnavailable` (SCBA low-air threshold, mayday, PASS alarm, fatigue overload)
  4. `RouteBlocked` (door closure, collapse risk spike, smoke tenability exceeded)
  5. `Explosion` / `Collapse` (instantaneous structural/overpressure invalidation)
  6. `SensorConfidenceChanged` (sharp confidence drop creating conflict/uncertainty)
  7. `SimulationChanged` (injected runtime event or manual scenario seek/override)
- **Incremental Replanning & `MissionDiff` Generation:**
  - Avoids full blind thrashing: computes impacted subset via reverse index (`room_id / victim_id / responder_id -> MissionIDs`), preserves stable `MissionID`s when intent is unchanged, increments `plan_revision`, and emits atomic `MissionDiff` records (`old_snapshot_summary`, `new_snapshot_summary`, `trigger_reason`, `confidence`, `affected_missions`, `reassigned_responders`, `rerouted_paths`).

---

### Phase 6.8 — Command Recommendation Engine (`recommendations/`)
- **All 11 Advisory Classes (`CommandRecommendationKind`):**
  1. `EvacuateFloor`
  2. `SealZone`
  3. `VentilateArea`
  4. `DeployAdditionalCrew`
  5. `RequestMedical`
  6. `AvoidCorridor`
  7. `UseStaircase`
  8. `CloseElevator`
  9. `SearchRoom`
  10. `DelayEntry`
  11. `ImmediateWithdrawal`
- **Advisory Record Contract (`MissionRecommendation`):**
  - Every recommendation explicitly carries `Reason` (structured human-readable explanation), `Confidence` `[0..1]`, `Evidence` (list of room IDs, sensor metrics, prediction deltas, or SCBA readings supporting it), `MissionPriority`, `MissionRisk`, expiration TTL, and advisory disclaimer metadata (`non_autonomous_advisory = true`).
  - Operator override/acknowledgement workflow (`Acknowledge`, `Approve`, `Dismiss` with required reason) feeds audit timeline cleanly.

---

### Phase 6.9 — Mission Timeline & Recorder (`timeline/`)
- **Recorded Event Categories (`MissionEventKind`):**
  `MissionCreation`, `MissionAssignment`, `MissionAcceptance`, `ExecutionUpdate`, `MissionReplanning`, `MissionCompletion`, `MissionFailure`, `MissionCancellation`, `CommandRecommended`, `CommandAcknowledged`.
- **Append-Only Journal & Binary Replay (`MissionTimelineRecorder`):**
  - Stores monotonically sequenced `MissionTimelineEntry` records anchored to synchronized timestamps (`TimeSyncMetadata`), with bounded ring/ledger option (`max_entries`) and deterministic `"FVMR"` (`0x46564D52U`) binary serialization + JSON export + FNV-1a checksum integrity.
  - Supports seek, snapshot reconstruction at any sequence `seq`, and bit-for-bit replay verification.

---

### Phase 6.10 — Verification, Benchmarks & Quality Gates (`verification/`)
- **Scale & Performance Budgets (Hard Targets):**
  - `1000` simultaneous occupants (`VictimPrioritizationEngine`)
  - `100` firefighters (`FirefighterAssignmentEngine`)
  - `500` active simultaneous missions (`MissionPlanner` + `MissionLifecycleManager` + `DynamicReplanningEngine`)
  - `100` mission updates/sec (`< 10 ms` average update cycle, compatible with non-blocking `60 FPS` / `16.6 ms` twin rendering budgets)
  - Zero memory leaks (`ASan` + macOS `leaks --atExit`) and zero data races (`TSan`).
- **Verification Matrix (Required for EVERY Subphase 6.1–6.10):**
  - Clang Static Analyzer (`0` warnings across all `shared/mission/src/**/*.cpp`)
  - Strict C++17 build (`-std=c++17 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`)
  - C++20 `ASan+UBSan` and `TSan`
  - Unit & stress tests in `tests/unit/` registered in [tests/unit/CMakeLists.txt](../../tests/unit/CMakeLists.txt)
  - Dependency & no-hardware/no-UI audit
  - `./tools/verify-phase0.sh` and `./qnx/momentics/verify-fresh-clone.sh`

---

## 4. Threading, Memory Ownership & Lock Hierarchy

Every stateful manager in Phase 6 (`VictimPrioritizationEngine`, `FirefighterAssignmentEngine`, `SafeRoutePlanner`, `MissionPlanner`, `MissionLifecycleManager`, `DynamicReplanningEngine`, `CommandRecommendationEngine`, `MissionTimelineRecorder`, and top-level `MissionOrchestrator` if added) obeys `core::kIsSingleOwnerNonCopyable<T>`:

- **Lock Ordering (Never Nest Arbitrary Sibling Locks):**
  1. `MissionCoordinator / Planner` outer lock (`planner_mutex_`)
  2. `MissionLifecycleManager::mutex_`
  3. `MissionTimelineRecorder::mutex_` (leaf lock)
  4. `events::EventBus::publish_event(...)` invoked strictly **after** releasing engine locks or only calling `EventBus`'s lock-safe non-blocking `publish_event`, and subscriber callbacks execute outside all Mission Engine locks.
- **Immutable Snapshots:** External callers (`qnx/mission` service or future Phase 7 gateway/UI adapters) always receive `MissionSnapshot`, `std::vector<MissionRecommendation>`, or `MissionDiff` by value with zero exposed internal pointers or references.

---

## 5. Subphase Execution Discipline

This architecture document freezes **Phase 6** before code generation. Implementation shall proceed **one subphase at a time** in strict order (`6.1` → `6.2` → ... → `6.10`), stopping after each subphase for verification, documentation, commit, push to `origin/main`, and explicit user approval before starting the next subphase.
