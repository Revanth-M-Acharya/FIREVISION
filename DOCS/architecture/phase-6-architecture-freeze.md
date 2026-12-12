# FireVision — Phase 6 Architecture Freeze & Refined Blueprint (v2.0)
## `shared/mission/` — Software-Only Tactical Mission Engine

**Status:** ARCHITECTURE FINALIZED & FROZEN (Pre-Implementation Blueprint)  
**Target Platform:** QNX Neutrino SDP 8.0 / C++17 (`C++20` Sanitizer-Clean)  
**Prerequisites Completed & Frozen:** Phase 0 (Foundation), Phase 1 (QNX Core), Phase 2 (Building State Engine), Phase 3 (Sensor Intelligence), Phase 4 (Digital Twin), Phase 5 (Simulation & Scenario Engine)  
**Audit Companion:** [phase-6-architecture-audit.md](../verification/phase-6-architecture-audit.md)  
**Reference Contracts:** [06-overall-system-architecture.md](../06-overall-system-architecture.md), [10-dynamic-mission-graph.md](../10-dynamic-mission-graph.md), [thread-ownership.md](thread-ownership.md), [phase-5-architecture-plan.md](phase-5-architecture-plan.md)

---

## 1. Responsibility Boundaries & Ownership Rules

### 1.1 Strict Ownership Partition

`shared/mission/` is a pure **software-only tactical decision-support module**.

- **Mission Engine NEVER Owns:**
  - `Building`, `Floors`, `Rooms`, `Zones` (owned by Phase 2 BSM / Static Model)
  - `Sensors` (owned by Phase 2 BSM & Phase 3 Sensor Framework)
  - `Fire`, `Smoke`, `HazardMaps` (owned by Phase 3 Hazard Engine & Phase 5 Physics/Simulation)
  - `OccupantState`, `FirefighterState` (owned by Phase 2 BSM, Phase 3 Occupancy/Twin, Phase 5 Simulation)
  - `DigitalTwinState`, `RenderingState`, `Camera`, `Mesh`, `SceneGraph` (owned by Phase 4 Digital Twin)
  - Physical hardware, actuators, ESP32, MQTT, cameras, GPIO, serial, USB, networking, or UI widgets.
- **Mission Engine ONLY Owns:**
  - `Missions` (`MissionState`, `MissionGraph`, `MissionObjective`, `MissionConstraints`)
  - `Assignments` (`MissionAssignment`)
  - `Priorities` (`VictimPriorityQueue`, `MissionPriority`)
  - `Routes` (`RoutePlan`, `RouteRequest`, `RouteResult`)
  - `Recommendations` (`MissionRecommendation`, `MissionCommand`)
  - `MissionTimeline` & `MissionHistory` (`MissionTimelineRecorder`, `MissionReplayMetadata`)
  - `DecisionMetadata` (`MissionDecision`, `MissionReason`, `MissionScore`, `MissionRisk`)

### 1.2 Immutable Input Model (`MissionInputSnapshot`)

Mission Engine never mutates world state. Every cycle consumes a strictly `const`, self-contained immutable value snapshot assembled upstream:

```
Simulation (Phase 5)
↓
Building State Snapshot (Phase 2 — WorldStateSnapshot)
↓
Sensor Snapshot (Phase 3 — Fused Sensor Frame)
↓
Hazard Snapshot (Phase 3 — RoomHazardAssessment)
↓
Digital Twin Snapshot (Phase 4 — Read-Only View Metadata)
↓
MissionInputSnapshot (const) ──► Mission Engine ──► Immutable MissionSnapshot
```

Zero mutable references to upstream engines, zero shared mutable pointers, and zero hidden side-effect writes.

---

## 2. Dependency Hierarchy & Acyclic Decision Pipeline

### 2.1 Unidirectional Compile-Time Chain

```mermaid
flowchart TB
  Front["frontend/ (Phase 7)"]
  GW["gateway/"]
  QNX["qnx/ Services"]
  Mission["shared/mission (Phase 6 — firevision_mission)"]
  Sim["shared/simulation (Phase 5)"]
  Twin["shared/digital_twin (Phase 4)"]
  Sens["shared/sensors (Phase 3)"]
  Shared["shared/{core,time,events,serialization,interfaces,validation,logger,spatial,graph}"]
  Dom["shared/domain"]
  Geom["shared/geometry"]
  Units["shared/units"]

  Front --> GW --> QNX --> Mission --> Sim --> Twin --> Sens --> Shared --> Dom --> Geom --> Units
```

### 2.2 Strictly Acyclic Decision Pipeline

Every update tick flows strictly forward with **zero feedback loops** and **zero cyclic execution**:

```mermaid
flowchart LR
  In["MissionInputSnapshot\n(Immutable Inputs)"] --> Prio["Prioritization (6.2)"]
  Prio --> Assign["Assignment (6.3)"]
  Assign --> Route["Route Planning (6.4)\nRouteRequest -> RouteResult"]
  Route --> Plan["Mission Planning (6.5)"]
  Plan --> Life["Lifecycle Update (6.6)"]
  Life --> Replan["Dynamic Replanning (6.7)"]
  Replan --> Rec["Command Recommendation (6.8)"]
  Rec --> Snap["Immutable MissionSnapshot\n(Atomic Swap)"]
  Snap --> Recd["Mission Timeline Recorder (6.9)"]
  Recd --> GW["Gateway (Read-Only Consumer)"]
  GW --> UI["Frontend (Phase 7 Consumer)"]
```

---

## 3. Immutable `MissionSnapshot` & Multi-Layer Versioning

### 3.1 Immutable `MissionSnapshot`

Every update atomically publishes a complete, immutable `MissionSnapshot` (held via `std::shared_ptr<const MissionSnapshot>` and swapped atomically or double-buffered):

- `MissionList` (`std::vector<MissionState>` + acyclic `MissionGraph`)
- `Assignments` (`std::vector<MissionAssignment>`)
- `Priorities` (`std::vector<VictimPriorityEntry>`)
- `RoutePlans` (`std::vector<RouteResult>`)
- `RecommendationList` (`std::vector<MissionRecommendation>`)
- `DecisionEvidence` (`std::vector<MissionDecision>`)
- `ConfidenceScores` (`MissionConfidenceSummary`)
- `MissionStatistics` (`MissionStatistics`)
- `MissionVersion`, `AssignmentVersion`, `RouteVersion`, `DecisionVersion`, `RecommendationVersion`, `MissionSnapshotVersion`
- `Timestamp` (`time::Timestamp` + `time::TimeSyncMetadata`)
- `SimulationTick` (`std::uint64_t`)
- `ReplayMetadata` (`MissionReplayMetadata`, `replay_mode_read_only` flag)

### 3.2 Monotonic Sub-Versioning

Every state mutation increments its domain counter monotonically and bumps `MissionSnapshotVersion`:
- `MissionVersion` — incremented when missions are created, updated, or transitioned.
- `AssignmentVersion` — incremented on responder allocation/rebalancing changes.
- `RouteVersion` — incremented on dynamic graph/path recalculation.
- `DecisionVersion` — incremented on scoring/planner decision updates.
- `RecommendationVersion` — incremented when operator recommendations change.
- `MissionSnapshotVersion` — monotonic global epoch across all published snapshots.

Old snapshots remain strictly `const` and unmodified; deterministic replay reproduces identical versions and decisions bit-for-bit.

---

## 4. Subphase Architecture & AI Extension Points (`6.1` – `6.10`)

### 4.1 Canonical Module Tree (`shared/mission/`)

```text
shared/mission/
├── CMakeLists.txt
├── README.md
├── include/firevision/mission/
│   ├── mission.hpp
│   ├── mission_types.hpp
│   ├── domain/
│   │   ├── mission_domain_types.hpp       # 6.1 All 32 immutable/single-owner types + versions
│   │   └── mission_codec.hpp              # 6.1 Deterministic FVMN binary/JSON + validator
│   ├── victim/
│   │   ├── victim_strategy.hpp            # 6.2 IVictimScoringStrategy + RuleBased default
│   │   └── victim_prioritization_engine.hpp
│   ├── assignment/
│   │   ├── assignment_strategy.hpp        # 6.3 IFirefighterAssignmentStrategy + RuleBased default
│   │   └── firefighter_assignment_engine.hpp
│   ├── routing/
│   │   ├── route_strategy.hpp             # 6.4 IRouteCostStrategy + RuleBased default
│   │   ├── route_types.hpp                # 6.4 RouteRequest, RouteResult, 6 route profiles
│   │   └── safe_route_planner.hpp         # 6.4 Isolated A* / Dijkstra route solver
│   ├── planner/
│   │   └── mission_planner.hpp            # 6.5 9 mission kinds + DAG validator
│   ├── lifecycle/
│   │   └── mission_lifecycle_manager.hpp  # 6.6 13-state validated FSM
│   ├── replanning/
│   │   └── dynamic_replanning_engine.hpp  # 6.7 Delta trigger index + MissionDiff
│   ├── recommendations/
│   │   ├── recommendation_strategy.hpp    # 6.8 IRecommendationStrategy + RuleBased default
│   │   └── command_recommendation_engine.hpp # 6.8 Non-executing advisory engine (11 kinds)
│   ├── timeline/
│   │   └── mission_timeline_recorder.hpp  # 6.9 Append-only journal, FVMR codec & Read-Only Replay
│   └── verification/
│       ├── mission_benchmark.hpp          # 6.10 1000/100/500 @ 100 Hz benchmarks
│       └── mission_verifier.hpp           # 6.10 Determinism, DAG & replay verification
└── src/
```

### 4.2 Phase 6.1 — Mission Domain Model & DAG Invariants
- Defines all 32 required domain abstractions (`MissionID`, `MissionStatus`, `MissionPriority`, `MissionObjective`, `MissionAssignment`, `MissionResult`, `MissionMetadata`, `VictimProfile`, `ResponderProfile`, `MissionZone`, `MissionCheckpoint`, `MissionProgress`, `MissionStatistics`, `MissionConstraints`, `MissionSnapshot`, `MissionState`, `MissionCommand`, `MissionRecommendation`, `MissionScore`, `MissionRisk`, `MissionReason`, `MissionTimelineEntry`, `MissionEvent`, `MissionDecision`, `MissionOutcome`, `MissionGraph`, `MissionDependency`, `MissionPlannerState`, `MissionExecutionState`, `MissionHistory`, `MissionRecorderMetadata`, `MissionReplayMetadata`).
- Every `MissionState` node explicitly carries `MissionID`, `ParentMission`, `ChildMissions`, `Dependencies`, `Priority`, `State`, `Confidence`, `Evidence`, `CreationTick`, and `Version`.
- `MissionGraphValidator` enforces strict acyclicity (DFS 3-color DAG check) on every graph update.

### 4.3 Phase 6.2 — Victim Prioritization & `IVictimScoringStrategy`
- **Buckets:** `Critical`, `High`, `Medium`, `Low`, `AlreadySafe`, `AlreadyRescued`, `Missing`, `Trapped`.
- **Outputs:** `(priority_score, survivability, estimated_rescue_time_s, danger_index)`.
- **AI Strategy Interface:** `IVictimScoringStrategy` (default `RuleBasedVictimScoringStrategy`; extensible in Phase 8 for ML/CV/Hybrid models without changing Mission Engine).

### 4.4 Phase 6.3 — Firefighter Assignment & `IFirefighterAssignmentStrategy`
- Consumes SCBA bar/air margin, biometrics, mission status, equipment loadout, hazard zones, distance, and route cost estimates.
- Enforces anti-overload cap, workload balancing, nearest qualified primary responder, backup responder pairing, and mandatory RIT standby reserve.
- **AI Strategy Interface:** `IFirefighterAssignmentStrategy` (default `RuleBasedAssignmentStrategy`).

### 4.5 Phase 6.4 — Isolated Safe Route Planner & `IRouteCostStrategy`
- Strictly isolated subsystem: `MissionPlanner` never implements graph search (`A*`/`Dijkstra`) or edge weighting. All pathfinding happens via `RouteRequest -> SafeRoutePlanner -> RouteResult`.
- **Algorithms:** `AStar` and `Dijkstra` over time-aware & risk-aware dynamic edge weights (`Smoke`, `Heat`, `Gas`, `Blocked`, `CollapseRisk`, `FireSpreadPrediction`).
- **Outputs:** `PrimaryRoute`, `BackupRoute`, `EmergencyRoute`, `EvacuationRoute`, `FirefighterRoute`, `VictimRoute`.
- **AI Strategy Interface:** `IRouteCostStrategy` (default `RuleBasedRouteCostStrategy`).

### 4.6 Phase 6.5 — Automated Mission Planner
- Generates `Search`, `Rescue`, `Suppression`, `Evacuation`, `Medical`, `Containment`, `Isolation`, `Recon`, and `Monitor` missions with `Goal`, `AssignedTeam`, `Priority`, `Deadline`, `Risk`, `ExpectedDuration`, `Dependencies`, and acyclic `MissionGraph` validation.

### 4.7 Phase 6.6 — Mission Lifecycle Manager (13-State FSM)
- Governs `Created`, `Queued`, `Assigned`, `Accepted`, `Executing`, `Waiting`, `Paused`, `Blocked`, `Replanned`, `Completed`, `Cancelled`, `Failed`, `TimedOut` with transition matrix validation, monotonic timestamps, and replay compatibility.

### 4.8 Phase 6.7 — Dynamic Replanning Engine
- Triggers on fire spread, victim movement, firefighter unavailability, route blocked, explosion, structural collapse, sensor confidence change, or simulation change; generates minimal `MissionDiff` (`Old`, `New`, `Reason`, `Confidence`).

### 4.9 Phase 6.8 — Non-Executing Command Recommendation Engine & `IRecommendationStrategy`
- **Strictly Advisory Only:** Only recommends, explains, ranks, scores, justifies, attaches evidence, and computes confidence across all 11 kinds (`EvacuateFloor`, `SealZone`, `VentilateArea`, `DeployAdditionalCrew`, `RequestMedical`, `AvoidCorridor`, `UseStaircase`, `CloseElevator`, `SearchRoom`, `DelayEntry`, `ImmediateWithdrawal`).
- **Forbidden:** Never moves firefighters, opens doors, triggers alarms, mutates missions, or alters building state.
- **AI Strategy Interface:** `IRecommendationStrategy` (default `RuleBasedRecommendationStrategy`).

### 4.10 Explainable AI Decision Contract (`MissionDecision`)
Every decision and recommendation MUST populate:
`ConfidenceScore`, `EvidenceList`, `SupportingSensors`, `SupportingHazards`, `ReasonCodes`, `DecisionTimestamp`, `DecisionVersion`, and `DecisionSource`. Opaque decisions without evidence/reason codes fail validation.

### 4.11 Phase 6.9 — Append-Only Timeline & Read-Only Replay
- Records `Creation`, `Assignment`, `Acceptance`, `Execution`, `Replanning`, `Completion`, `Failure`, and `Cancellation` deterministically into `"FVMR"` binary & JSON journals.
- **Strict Replay Mode Safety:** In `ReplayMode`, mutating planners/replanning/command generation are locked out (read-only reconstruction of historical immutable `MissionSnapshot`s only).

---

## 5. Threading, Memory Ownership, Serialization & Performance Budgets

- **Threads & Lock Order:**
  - Dedicated logical roles: **Scheduler Thread**, **Worker Threads** (strategy evaluation/routing over const inputs), **Recorder Thread** (append-only journal/checkpoint serialization), **Gateway Thread** (lock-free read of `std::shared_ptr<const MissionSnapshot>` via atomic swap).
  - Outer `PlannerMutex` → `LifecycleMutex` → leaf `RecorderMutex`. Zero `events::EventBus::publish_event` calls while holding any Mission Engine mutex.
- **Memory & Ownership:** Single-owner (`core::kIsSingleOwnerNonCopyable<T>`), RAII, move semantics, bounded history buffers, zero raw owning pointers, zero shared mutable ownership.
- **Serialization (`MissionCodec` / `MissionTimelineCodec`):** Fixed little-endian framing, magic headers (`"FVMN"`, `"FVMR"`), explicit `ContractVersion` (`major.minor.patch`) forward/backward compatibility checks, FNV-1a checksums, zero platform-dependent struct padding.
- **Hard Performance Budgets (Phase 6.10 Verification Targets):**
  - `1000` occupants, `100` firefighters, `500` active simultaneous missions, `100` mission updates/sec (`100 Hz` simulation compatible, `60 FPS` UI non-blocking):
    - Mission generation: `< 10 ms`
    - Mission update / replan: `< 5 ms`
    - Recommendation generation: `< 3 ms`
    - Zero memory leaks (`ASan`, `leaks --atExit`), zero data races (`TSan`).
