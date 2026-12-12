# Phase 5.6 — Emergency Timeline Engine (`shared/simulation/timeline/`)

**Subphase:** 5.6 (Emergency Timeline Engine)  
**Primary Headers:** [emergency_timeline_types.hpp](../../shared/simulation/include/firevision/simulation/timeline/emergency_timeline_types.hpp), [emergency_timeline_engine.hpp](../../shared/simulation/include/firevision/simulation/timeline/emergency_timeline_engine.hpp), [simulation.hpp](../../shared/simulation/include/firevision/simulation/simulation.hpp)  
**Sources:** [emergency_timeline_types.cpp](../../shared/simulation/src/timeline/emergency_timeline_types.cpp), [emergency_timeline_engine.cpp](../../shared/simulation/src/timeline/emergency_timeline_engine.cpp)

## 1. Architecture & Runtime Orchestration

Phase 5.6 provides the unified synthetic emergency simulation orchestrator inside [shared/simulation/](../../shared/simulation/CMakeLists.txt), executing Phases 5.1–5.5 in a single deterministic tick loop while maintaining strict boundaries (zero `shared/digital_twin` compile/link dependencies, zero Phase 6 mission dispatching, zero physical hardware):

```mermaid
flowchart LR
  SC["ScenarioEngine\n(5.1)"] --> EV["EventInjectionEngine\n(5.2)"]
  EV --> FIRE["FireDynamicsSimulator\n(5.5)"]
  FIRE --> HUM["HumanBehaviorSimulator\n(5.4)"]
  HUM --> SENS["VirtualSensorSimulator\n(5.3)"]
  SENS --> OUT["ScenarioOutcomeEvaluation\n& SimulationWorldUpdatePacket"]
```

## 2. Capabilities & Control Surface

- **Lifecycle & Time Scaling (`EmergencyTimelineEngine`):** `initialize`, `initialize_preset`, `start`, `pause`, `resume`, `stop`, `set_time_scale` (`0.05x..100x`), `step`, `run_until`, and `reset`.
- **Milestones, Checkpoints & Deterministic Seek:** Tracks scenario `IncidentTimelineMilestoneState` progression, automatically captures periodic `TimelineCheckpoint` records (`capture_checkpoint`), injects runtime events (`inject_runtime_event`), and supports rewind/fast-forward `seek_to(target_elapsed_s)` with exact deterministic state reconstruction.
- **Canonical Downstream Output (`SimulationWorldUpdatePacket`):** Packages building facility geometry, compartment fire states, simulated agents/responders, and synthetic virtual sensor telemetry stamped `environment_tag = "SIMULATED"` for downstream BSM (`WorldStateManager`) ingestion.
- **Incident Trace Persistence (`TimelineTraceCodec`):** `"FVTL"` (`0x4656544CU`) binary codec with FNV-1a checksum and bounds checks, structured JSON export (`to_json`), and binary file save/load.
