# FireVision Phase 5 Architecture Plan — Simulation & Scenario Engine (`shared/simulation/`)

## 1. Objective & Provenance Boundary

Phase 5 builds a software-only, deterministic synthetic emergency simulation ecosystem under `shared/simulation/` (`firevision_simulation`). It acts strictly as an external synthetic **producer** feeding FireVision's completed Phase 2 (Building State Engine), Phase 3 (Intelligence Engine), and Phase 4 (Digital Twin) without modifying or bypassing any safety-critical Phase 0–4 component. Every generated entity, event, sensor sample, and scenario preserves explicit `simulated` provenance (`environment = "SIMULATED"`).

## 2. Unidirectional Dependency Hierarchy

```mermaid
flowchart TB
  Units["shared/units"] --> Geom["shared/geometry"]
  Geom --> Dom["shared/domain"]
  Dom --> Shared["shared/{core,time,events,interfaces,validation,serialization,diagnostics,graph,state_machine}"]
  Shared --> Sensors["shared/sensors (Phase 3)"]
  Sensors --> Twin["shared/digital_twin (Phase 4)"]
  Twin --> Sim["shared/simulation (Phase 5)"]
  Sim -.->|"Adapters / Ingress Envelopes (downward binding only in services/tests)"| Svc["qnx/* Services (WorldStateManager, BsmDigitalTwinBridge, TwinGatewayService)"]
```

- `shared/simulation/` **depends only downward** on `shared/units`, `shared/geometry`, `shared/domain`, `shared/{core,logger,time,events,interfaces,serialization,validation,diagnostics,spatial,graph}`, `shared/sensors`, and `shared/digital_twin`.
- `shared/simulation/` **never depends on** `qnx/*`, `gateway/*`, `frontend/*`, hardware drivers, or GUI frameworks.

## 3. Subphase Breakdown (`5.1` – `5.10`)

| Subphase | Subsystem | Module Path | Key Capabilities |
| :--- | :--- | :--- | :--- |
| **5.1** | **Scenario Engine** | `scenario/` | 16 scenario presets, building/origin/weather/HVAC/occupants/firefighters/sensors/objectives/timeline/rules, validator, JSON/`"FVSM"` serialization |
| **5.2** | **Event Injection Engine** | `events/` | Timestamped, prioritized event queue, dependencies, rollback & deterministic replay |
| **5.3** | **Virtual Sensor Simulator** | `virtual_sensors/` | Virtual models for all modalities with noise, delay, packet loss, drift, false alarms, battery/RSSI & offline states |
| **5.4** | **Human Behaviour Simulator** | `humans/` | 8 roles, panic/confusion/congestion, hazard avoidance, search patterns & victim rescue |
| **5.5** | **Fire Dynamics Simulator** | `physics/` | Fast deterministic compartment thermal/smoke/CO/CO2/visibility/flashover/backdraft/ventilation/suppression model |
| **5.6** | **Emergency Timeline Engine** | `timeline/` | Pause/resume/seek/step/fast-forward/slow-motion, bookmarks, checkpoints & critical markers |
| **5.7** | **Training Mode** | `training/` | Instructor runtime mutations (spawn/kill/recover/weather) & 4 difficulty presets |
| **5.8** | **Benchmark Engine** | `benchmark/` | 100-floor / 10,000-occupant / 5,000-sensor / 500-firefighter scale & `<= 20 ms` tick telemetry |
| **5.9** | **Scenario Authoring Toolkit** | `scenario/` | Builder API for timeline, rules, triggers, parameters, versioning & schema checks |
| **5.10** | **Verification** | `tests/unit/` | End-to-end deterministic replay, stress, sanitizers, `leaks`, Clang SA & repo gates |

## 4. Coding & Safety Standards

- Modern C++17 (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`) compatible with QNX SDP 8.0 (`qcc`/`q++`) and macOS/Linux verification.
- Single-owner non-copyable engine classes (`core::kIsSingleOwnerNonCopyable`), RAII everywhere, zero raw `new`/`delete`, acyclic leaf mutexes, out-of-line vector copy constructors/assignments on snapshot value types, and zero mutable global state.
