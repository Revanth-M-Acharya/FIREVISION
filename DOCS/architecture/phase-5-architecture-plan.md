# FireVision Phase 5 Architecture Plan — Simulation & Scenario Engine (`shared/simulation/`)

## 1. Objective

Phase 5 builds a software-only, deterministic synthetic emergency simulation ecosystem under `shared/simulation/` (`firevision_simulation`). It acts strictly as an external synthetic **producer** feeding FireVision's completed runtime pipeline without modifying or bypassing any safety-critical Phase 0–4 component. Every generated entity, event, sensor sample, and scenario preserves explicit synthetic provenance (`environment = "SIMULATED"`).

- **Zero hardware coupling:** No ESP32, no real sensors, no physical cameras, no MQTT devices, no serial/GPIO/udev/libusb drivers.
- **Zero Phase 6–8 scope creep:** Simulation owns only synthetic world generation, time-stepped physical approximations, injected anomalies, virtual sensors, and synthetic responder/occupant behaviors. Operational mission planning/dispatch lives in Phase 6 (`Mission Engine`), operator UI in Phase 7 (`Frontend`), and external CV/foundation models in Phase 8 (`AI Integration`).

## 2. Compile-Time Dependency Hierarchy vs. Runtime Data Flow

Maintaining a strict separation between **compile-time build layering** and **runtime data flow** keeps CMake dependency checking acyclic while ensuring the simulator remains renderer-agnostic.

### 2.1 Compile-Time Dependency Hierarchy

In [CMakeLists.txt](../../CMakeLists.txt), subdirectories are ordered strictly bottom-up, with `shared/simulation/` positioned downstream of `shared/digital_twin` in the build order while linking **only** downward to `shared/sensors` and foundational `shared/` libraries (`firevision_sensors`, `firevision_spatial`, `firevision_graph`, `firevision_events`, `firevision_serialization`, `firevision_validation`, `firevision_diagnostics`, `firevision_core`, `firevision_logger`, `firevision_time`, `firevision_domain`, `firevision_geometry`, `firevision_units`).

```mermaid
flowchart TB
  Frontend["Frontend (Phase 7)"]
  Gateway["Gateway (qnx/gateway)"]
  Mission["Mission Engine (Phase 6)"]
  Sim["Simulation (Phase 5 — shared/simulation)\nLinks only to shared/sensors & below;\n0 includes from shared/digital_twin"]
  Twin["Digital Twin (Phase 4 — shared/digital_twin)"]
  Sens["Sensor Intelligence (Phase 3 — shared/sensors)"]
  Shared["Shared Infrastructure (core, logger, time, events,\nserialization, validation, diagnostics, spatial, graph)"]
  Dom["Canonical Domain (shared/domain)"]
  Geom["Geometry (shared/geometry)"]
  Units["Units (shared/units)"]

  Frontend --> Gateway --> Mission --> Sim --> Twin --> Sens --> Shared --> Dom --> Geom --> Units
```

**Enforced compile-time rules ([shared/simulation/CMakeLists.txt](../../shared/simulation/CMakeLists.txt)):**
- Zero `#include` directives from `shared/digital_twin/` (`BuildingRenderer`, `BuildingGeometryInput`, `MeshBuilder`, `Camera`, `SceneGraph`, `RenderSnapshot`).
- Zero upward dependencies on `qnx/*`, `gateway/*`, `frontend/*`, hardware drivers, or GUI frameworks.

### 2.2 Runtime Data Flow

At runtime, the Simulation Engine produces canonical synthetic facility snapshots, injected events, and virtual telemetry that enter the platform strictly through the Building State Engine (`WorldStateManager`), never bypassing BSM to drive Digital Twin or Frontend directly:

```mermaid
flowchart LR
  SimRT["Simulation\n(Phase 5 Producer)"] --> BSM["Building State Engine\n(Phase 2 WorldStateManager)"]
  BSM --> SensFW["Sensor Framework"]
  SensFW --> Fusion["Sensor Fusion"]
  Fusion --> Pred["Prediction"]
  Pred --> Hazard["Hazard Engine"]
  Hazard --> Risk["Risk Engine"]
  Risk --> Decision["Decision Engine"]
  Decision --> TwinRT["Digital Twin\n(Phase 4 Renderer)"]
  TwinRT --> MissionRT["Mission Engine\n(Phase 6 — Consumes State & AI)"]
  MissionRT --> FrontRT["Frontend\n(Phase 7 Operator UI)"]
```

## 3. Planned Subphases & Scope Boundaries

- **Phase 5.1 — Scenario Engine (`scenario/`):** 16 deterministic disaster archetypes, `ScenarioCatalog`, schema/domain `ScenarioValidator`, `"FVSM"` binary & JSON codecs (`ScenarioCodec`), canonical renderer-agnostic `ScenarioFacilitySnapshot`, synthetic `SimulatedResponderBehavior`, simulation outcome metrics (`ScenarioEvaluationCriterion`), and `ScenarioEngine`.
- **Phase 5.2 — Event Injection Engine (`events/`):** Deterministic event injection with dependencies, priority ordering, rollback/replay, and synthetic provenance. *(Awaiting approval.)*
- **Phase 5.3 — Virtual Sensor Simulator (`virtual_sensors/`):** Noise, delay, packet loss, calibration drift, false positives/negatives, battery/offline faults across all supported virtual sensor kinds.
- **Phase 5.4 — Human Behaviour Simulator (`humans/`):** Deterministic synthetic motion, congestion, panic, waiting, helping, and synthetic search/retreat behaviors (no Phase 6 mission assignment).
- **Phase 5.5 — Fire Dynamics Simulator (`physics/`):** Fast deterministic room/floor fire, smoke, heat, visibility, CO/CO2, toxicity, suppression, flashover, backdraft, and HVAC/door/window propagation.
- **Phase 5.6–5.10 — Timeline, Replay/Comparison, Verification (`timeline/`, `serialization/`, `benchmark/`, `verification/`):** Unified deterministic timeline stepping, seeded Monte Carlo / randomized stress validation, serialization codecs, and full QNX/host sanitizer verification.
