# Phase 3.8 — Firefighter Digital Twin

Status: **Implemented and Locally Verified (Host C++17 & C++20 ASan+UBSan+TSan)**
Target Platform: **QNX Neutrino SDP 8.0 / C++17 (QCC 12.2.0 baseline) & C++20**
Verification Summary: See [phase-3.8-completion.md](../verification/phase-3.8-completion.md)

---

## 1. Architecture Plan

Phase 3.8 introduces the **Firefighter Digital Twin** subsystem inside the frozen FireVision layer stack (`Units -> Geometry -> Domain -> Shared -> Services -> Applications`) with strictly acyclic dependencies:

- `shared/sensors` owns all firefighter twin domain contracts (`firefighter_twin_types.*`) and the stateful real-time fusion/tracking engine (`firefighter_twin_engine.*`).
- `FirefighterDigitalTwinEngine` consumes spatial hazard snapshots (`IHazardEngineSink`) from Phase 3.6 and occupancy movement/track updates (`IOccupancyIntelligenceSink`) from Phase 3.5, fusing wearable telemetry (`FirefighterTelemetryInput`) into live per-firefighter digital twin records (`FirefighterDigitalTwinState`) and squad rollups (`SquadDigitalTwinSnapshot`).
- `qnx/building-state` provides `BsmFirefighterTwinBridge` (`IFirefighterTwinSink`), which seeds candidate building exits from `StaticBuildingDigitalModel` and mirrors live firefighter positions, assignments, and oxygen/status alerts into `WorldStateManager::apply_firefighter_update` without granting `WorldStateManager` command authority.

```mermaid
flowchart LR
    T[Wearable & SCBA Telemetry] --> E[FirefighterDigitalTwinEngine]
    H[HazardEngine Snapshot<br/>Phase 3.6] --> E
    O[OccupancyIntelligenceEngine<br/>Phase 3.5] --> E
    E --> S[SquadDigitalTwinSnapshot &<br/>FirefighterDigitalTwinState]
    S --> C[FirefighterTwinBinaryCodec<br/>0x46564654 FVFT + JSON]
    S --> B[BsmFirefighterTwinBridge]
    B --> W[WorldStateManager<br/>Building State Service]
```

---

## 2. Folder Layout & File Manifest

| Layer | File | Responsibility |
| :--- | :--- | :--- |
| Shared (`shared/sensors`) | [firefighter_twin_types.hpp](../../shared/sensors/include/firevision/sensors/firefighter_twin_types.hpp) | Enumerations, SCBA/equipment/thermal/mission/comms structs, `IFirefighterTwinSink`, `FirefighterTwinBinaryCodec` (`"FVFT"`) |
| Shared (`shared/sensors`) | [firefighter_twin_types.cpp](../../shared/sensors/src/firefighter_twin_types.cpp) | String conversions, FNV-1a checksummed binary serialization/deserialization, and JSON export |
| Shared (`shared/sensors`) | [firefighter_twin_engine.hpp](../../shared/sensors/include/firevision/sensors/firefighter_twin_engine.hpp) | `FirefighterDigitalTwinEngine` and RAII `ScopedFirefighterTwinSink` |
| Shared (`shared/sensors`) | [firefighter_twin_engine.cpp](../../shared/sensors/src/firefighter_twin_engine.cpp) | Telemetry ingestion, exertion-based SCBA consumption, thermal exposure zoning, PASS watchdog, exit ETA, mission & Mayday lifecycle |
| Shared (`shared/sensors`) | [sensors.hpp](../../shared/sensors/include/firevision/sensors/sensors.hpp) | Umbrella header exposing Phase 3.8 headers |
| Shared (`shared/sensors`) | [CMakeLists.txt](../../shared/sensors/CMakeLists.txt) | Registers Phase 3.8 translation units in `firevision_sensors` |
| QNX Service (`qnx/building-state`) | [bsm_firefighter_twin_bridge.hpp](../../qnx/building-state/include/firevision/building_state/bsm_firefighter_twin_bridge.hpp) | `BsmFirefighterTwinBridge` (`IFirefighterTwinSink`) |
| QNX Service (`qnx/building-state`) | [bsm_firefighter_twin_bridge.cpp](../../qnx/building-state/src/bsm_firefighter_twin_bridge.cpp) | Exit seeding from static model & safe BSM `FirefighterDynamicState` synchronization |
| QNX Service (`qnx/building-state`) | [CMakeLists.txt](../../qnx/building-state/CMakeLists.txt) | Registers `bsm_firefighter_twin_bridge.cpp` in `firevision_building_state_lib` |
| Tests (`tests/unit`) | [phase3_8_firefighter_twin_test.cpp](../../tests/unit/phase3_8_firefighter_twin_test.cpp) | Deterministic unit, safety trigger, codec, BSM integration, and 4-thread concurrency verification |
| Tests (`tests/unit`) | [CMakeLists.txt](../../tests/unit/CMakeLists.txt) | Registers `phase3_3`..`phase3_8` executable and `ctest` targets |

---

## 3. State & Data Model Design

### Tracked Domains per Firefighter (`FirefighterDigitalTwinState`)

1. **Location & Live Tracking:** `current_floor`, `current_room`, `current_zone`, 3D `position`, velocity (`velocity_mps`), bounded breadcrumb trail, and nearest safe exit ETA (`nearest_exit_id`, `nearest_exit_distance_m`, `estimated_exit_eta_s`).
2. **Biometrics (`FirefighterBiometricHealth`):** Heart rate (`heart_rate_bpm`), core body temperature (`core_temp_c`), hydration/stress state, motionlessness duration, and overall health classification (`Nominal`, `ElevatedStrain`, `CriticalStrain`, `Incapacitated`, `Mayday`).
3. **SCBA Air Tank (`ScbaAirTankStatus`):** Cylinder pressure (`pressure_bar`), remaining air (`remaining_liters`), exertion-modulated consumption (`consumption_lpm`), time to depletion (`estimated_remaining_seconds`), and warning states (`Normal`, `LowAirWarning`, `CriticalVibralert`, `Depleted`).
4. **Equipment (`FirefighterEquipmentLoadout`):** Structured gear items (`EquipmentGearItem` — thermal camera, radio, PASS, axe/halligan, hose line, spare cylinder) with operational health and battery levels.
5. **Thermal State (`FirefighterThermalState`):** Ambient temperature, PPE suit exterior/interior temperatures, heat-flux estimate, and exposure zoning (`Cool`, `Warm`, `Caution`, `Critical`, `FlashoverImminent`).
6. **Mission (`FirefighterMissionAssignment`):** Assignment ID, objective type, target room/floor, status lifecycle (`Standby`, `Staging`, `EnRoute`, `ActiveSearch`, `Suppression`, `Rescue`, `Withdrawing`, `Completed`, `Aborted`), and elapsed duration.
7. **Comms (`FirefighterCommsState`):** Signal strength (`rssi_dbm`), packet loss, heartbeat age, watchdog state (`Connected`, `Degraded`, `Lost`, `MaydaySignal`), and auto-PASS / manual Mayday flags.

```mermaid
stateDiagram-v2
    [*] --> Standby
    Standby --> EnRoute : assign_mission()
    EnRoute --> ActiveSearch : enter_target_zone()
    EnRoute --> Suppression : engage_fire()
    ActiveSearch --> Rescue : victim_located()
    ActiveSearch --> Withdrawing : low_air_or_recall()
    Suppression --> Withdrawing : thermal_critical_or_low_air()
    Rescue --> Withdrawing : victim_extracted()
    Withdrawing --> Completed : reach_safe_exit()
    EnRoute --> Aborted : cancel_or_mayday()
    ActiveSearch --> Aborted : mayday_or_rit()
    Suppression --> Aborted : mayday_or_rit()
```

---

## 4. Safety & Deterministic Logic

- **Exertion-Scaled SCBA Depletion:** Air consumption scales continuously from resting baseline (~40 L/min) using heart rate, movement speed, and ambient thermal stress, updating `estimated_remaining_seconds` on every packet and raising `LowAirWarning` / `CriticalVibralert` / `recall_recommended` deterministically.
- **Auto-PASS & Watchdog Detection:** Zero movement combined with elapsed dwell exceeding configured thresholds triggers `auto_pass_triggered`; comms packet silence evaluated via `evaluate_watchdog(now_ns)` transitions comms health to `Degraded` or `Lost` and flags `rit_dispatch_required` when paired with strain, critical air, or Mayday.
- **Mayday & Clear Semantics:** `trigger_mayday(...)` immediately elevates health to `Mayday`, comms to `MaydaySignal`, and requests RIT dispatch; `clear_mayday(...)` restores normal watchdog monitoring once resolved.
- ** Tamper-Evident Binary Wire Codec:** `FirefighterTwinBinaryCodec` frames snapshots with magic `0x46564654U` (`"FVFT"`), schema version, big-endian payload fields, and an FNV-1a checksum verified before decode.

---

## 5. Thread Safety, Memory & Ownership Analysis

- **Ownership:** `FirefighterDigitalTwinEngine` owns all mutable `FirefighterDigitalTwinState` entries keyed by firefighter ID, telemetry history ring buffers, and registered sink handles under an internal `std::mutex`. All external snapshots (`snapshot()`, `find_firefighter()`) and callbacks receive immutable value copies outside lock contention risks (sink dispatch uses snapshots).
- **Concurrency:** `ScopedFirefighterTwinSink` unregisters callbacks automatically via RAII on scope exit to prevent dangling subscriber pointers. Verified race-free under Clang ThreadSanitizer across 4 concurrent worker threads injecting 800 mixed telemetry/hazard/occupancy updates.
- **Memory & Latency:** Zero dynamic allocations during steady-state packet fusion except bounded breadcrumb vector updates (capped per config). Host C++17 release (`-O2`) benchmarked **29,141.6 ns (~29.1 us)** mean end-to-end processing time per packet across 16 active firefighters and 800 packets.
