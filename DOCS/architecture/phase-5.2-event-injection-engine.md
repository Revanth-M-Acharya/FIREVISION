# Phase 5.2 — Deterministic Event Injection Engine (`shared/simulation/events/`)

**Subphase:** 5.2 (Event Injection Engine)  
**Primary Headers:** [event_injection_types.hpp](../../shared/simulation/include/firevision/simulation/events/event_injection_types.hpp), [event_injection_engine.hpp](../../shared/simulation/include/firevision/simulation/events/event_injection_engine.hpp), [simulation.hpp](../../shared/simulation/include/firevision/simulation/simulation.hpp)  
**Sources:** [event_injection_types.cpp](../../shared/simulation/src/events/event_injection_types.cpp), [event_injection_engine.cpp](../../shared/simulation/src/events/event_injection_engine.cpp)

## 1. Architecture & Boundary Discipline

Phase 5.2 extends [shared/simulation/](../../shared/simulation/CMakeLists.txt) with deterministic synthetic event scheduling, dependency DAG resolution, priority dispatch, transactional rollback, replay serialization, and optional synthetic `events::EventBus` emission, adhering strictly to [phase-5-architecture-plan.md](phase-5-architecture-plan.md).

- **Zero Digital Twin & Zero Hardware Coupling:** Uses zero headers or link targets from `shared/digital_twin/` and zero hardware drivers (no ESP32/MQTT/serial/GPIO/udev/libusb).
- **Zero Mission Engine Scope:** Produces only synthetic emergency fault/hazard state transitions (`SimulationWorldEffectsSnapshot`) and `"SIMULATED"`-tagged `events::BusEvent` envelopes; zero Phase 6 mission dispatching or responder assignment logic.
- **Deterministic Ordering:** Ready events with `trigger_time_s <= target_time_s` dispatch deterministically by `(trigger_time_s ASC, priority DESC, priority_tiebreak ASC, event_id ASC)`, iteratively re-evaluating unlocked downstream dependencies at equal or subsequent timestamps.

## 2. Supported Event Catalog (16 Synthetic Kinds)

`InjectedEventKind` covers all 16 required event categories:
`FireStarts`, `SmokeAppears`, `DoorCloses`, `DoorOpens`, `PowerFailure`, `CameraFailure`, `SensorFailure`, `CommunicationLoss`, `Explosion`, `Flashover`, `WaterLeakage`, `GasRelease`, `VictimCollapse`, `FirefighterMayday`, `PassAlarm`, and `ManualOverride`.

Each `InjectedEventSpec` specifies `event_id`, `priority` (`Low`, `Normal`, `High`, `Critical`), `priority_tiebreak`, `trigger_time_s`/`trigger_time_ns`, `depends_on_event_ids` + `DependencyMode` (`AllRequired` / `AnyRequired`), explicit target IDs (building/floor/room/door/sensor/camera/zone/occupant/firefighter), `magnitude`, `duration_s`, `manual_override_key`/`manual_override_value`, and mandatory `environment_tag = "SIMULATED"`.

## 3. Core Classes & Transactional Semantics

- **`EventInjectionValidator`:** Validates `"SIMULATED"` tag, non-zero `event_id`, finite non-negative time/magnitude/duration, required keys on `ManualOverride`, missing prerequisite references, self-dependencies, and DFS dependency cycle rejection.
- **`EventInjectionEngine`:** Single-owner, non-copyable (`mutex_`-guarded) manager driven by `time::SimulationClock`:
  - **Scheduling & Bridge:** `schedule_event`, `schedule_batch`, `import_scenario_timeline(ScenarioDefinition)` (bridges `ScenarioTimelineMilestone` entries), and immediate `inject_now`.
  - **Rollback:** `rollback_last()`, `rollback_to_sequence(seq)`, and selective `rollback_event(event_id)` (deterministic state reconstruction from `baseline_state` with automatic cascade rollback for invalidated downstream dependents).
  - **Replay & Bus Bridge:** `reset_for_replay()`, `export_replay_bundle()` / `load_replay_bundle()`, plus optional non-owning `attach_event_bus(events::EventBus*)` emitting synthetic `events::BusEvent` messages tagged with `environment=SIMULATED`.
- **`EventInjectionReplayCodec`:** `"FVEJ"` (`0x4656454AU`) binary serialization with FNV-1a checksum & bounded count checks, structured JSON export (`to_json`), and binary persistence (`save_binary_file` / `load_binary_file`).

## 4. Thread-Safety & Memory Safety Notes

- All public mutating/inspecting methods synchronize via `mutex_`; `EventJournalEntry` and `SimulationWorldEffectsSnapshot` implement out-of-line copy constructors and copy assignment operators using bounded copies for QNX GCC 12 `-Werror=alloc-size-larger-than` safety.
- Verified concurrently under C++20 `TSan`, `ASan+UBSan`, Clang Static Analyzer, and macOS `leaks`.
