# Phase 3.4 — Fire Behaviour Prediction

**Modules:**
- `shared/sensors/` (`firevision_sensors`, namespace `firevision::sensors`)
- `qnx/building-state/` (`firevision_building_state`, namespace `firevision::building_state` — digital twin bridge `BsmFirePredictionBridge`)

**Upstream Layer Dependencies:** `core`, `time`, `domain`, `geometry`, `units`, `serialization`, `sensors`  
**Downstream Dependency Isolation:** `shared/sensors` remains completely independent of `qnx/*`, `gateway/*`, `frontend/*`, and `simulation/*`. `BsmFirePredictionBridge` extracts geometry, door/window/stair/corridor openings, live dynamic barrier states, and fused hazards from `WorldStateManager` (`Services` layer) and feeds `FireBehaviourPredictor`.

---

## 1. Architecture Design & Folder Layout

Phase 3.4 provides a real-time, deterministic multi-compartment fire dynamics and smoke advection solver predicting **10 seconds**, **30 seconds**, **1 minute**, and **5 minutes** ahead across building rooms and zones.

```text
shared/sensors/
├── include/firevision/sensors/
│   ├── fire_prediction_types.hpp    # PredictionHorizon (10s/30s/1m/5m), FireMaterialClass,
│   │                                # CompartmentFireInput, OpeningVentilationInput, HvacFlowInput,
│   │                                # RoomFirePrediction, RiskZoneForecast, SafeZoneForecast,
│   │                                # HorizonSpreadPrediction, FirePredictionResult,
│   │                                # IFirePredictionSink, FirePredictionBinaryCodec ("FVFP")
│   ├── fire_prediction_engine.hpp   # ScopedFirePredictionSink, FireBehaviourPredictor
│   └── sensors.hpp                  # Umbrella header including fire prediction headers
└── src/
    ├── fire_prediction_types.cpp    # Material profiles, out-of-line bounded copies, FVFP binary + JSON
    └── fire_prediction_engine.cpp   # Coupled thermodynamic, convective, buoyancy & HVAC solver

qnx/building-state/
├── include/firevision/building_state/
│   └── bsm_fire_predictor_bridge.hpp  # BsmFirePredictionBridge : public sensors::IFusionOutputSink
└── src/
    └── bsm_fire_predictor_bridge.cpp  # Translates StaticBuildingModel + DynamicState + Fusion -> input
```

---

## 2. Physics Pipeline & Data Flow

```mermaid
flowchart LR
  BSM["WorldStateManager (Geometry + Doors + Env)"] --> Bridge["BsmFirePredictionBridge"]
  Fus["SensorFusionEngine (Phase 3.3)"] -->|"IFusionOutputSink"| Bridge
  Bridge -->|"FirePredictionInput"| Pred["FireBehaviourPredictor (dt=1s, 0..300s)"]
  Pred --> H10["Horizon 10s"]
  Pred --> H30["Horizon 30s"]
  Pred --> H1M["Horizon 1m"]
  Pred --> H5M["Horizon 5m"]
  H10 & H30 & H1M & H5M --> Sink["IFirePredictionSink / Codec (FVFP)"]
```

```mermaid
stateDiagram-v2
  [*] --> CompartmentInit: "Thermal Capacitance + Material Fuel + Seed State"
  CompartmentInit --> StepLoop: "dt = 1.0s up to 300.0s"
  StepLoop --> HeatAndSmokeGen: "t^2 HRR + Vent Factor - Sprinkler Damping - Wall/Window Loss"
  HeatAndSmokeGen --> InterRoomTransfer: "Doors, Fire-Rated Barriers, Corridors, Stairs, Pressurization"
  InterRoomTransfer --> HvacExchange: "Open-Damper Zone Smoke Coupling vs Closed Damper"
  HvacExchange --> ThresholdCheck: "Secondary Ignition + arrival_time_s"
  ThresholdCheck --> StepLoop: "Capture at 10s, 30s, 1m, 5m"
```

- **Compartment Thermodynamics:** Combines floor area, ceiling height, and `FireMaterialClass` (`NonCombustible`, `FireRetardant`, `StandardCommercial`, `HighFuelLoad`, `HazardousFuel`) with oxygen ventilation factor ($A_v \sqrt{h_v}$ from doors/exterior windows), sprinkler HRR damping (`sprinkler_hrr_damping`), enclosure heat loss, and exterior window venting.
- **Barriers, Stack Effect & HVAC:** Open or breached doorways and corridors transfer heat, smoke, and CO along conductance scaled by opening area and distance; closed `fire_rated` doors isolate compartments against smoke and thermal growth up to `fire_door_resistance_s`; upward vertical staircases apply `stack_effect_buoyancy_gain`; pressurized refuges/stairwells attenuate inflow (`0.05x`); HVAC distributes smoke across shared zones only when dampers are open (`!smoke_damper_closed`).
- **Horizon Snapshots & Classification:** Records complete `HorizonSpreadPrediction` snapshots at `10s`, `30s`, `1m`, and `5m` with `affected_rooms`, `temperature_growth_k`, `predicted_smoke_density`, `arrival_time_s`, `RiskZoneForecast`, and `SafeZoneForecast`.

---

## 3. Public APIs

| Component | Key Public Symbols |
|---|---|
| Prediction Contracts | `PredictionHorizon` (`TenSeconds`, `ThirtySeconds`, `OneMinute`, `FiveMinutes`), `FireMaterialClass`, `MaterialCombustionProfile`, `default_material_profile()`, `RoomPredictionZoneKind`, `CompartmentFireInput`, `OpeningVentilationInput`, `HvacFlowInput`, `FirePredictionInput`, `RoomFirePrediction`, `RiskZoneForecast`, `SafeZoneForecast`, `HorizonSpreadPrediction`, `FirePredictionResult`, `FirePredictionConfig`, `FirePredictionMetrics` |
| Engine & Sinks | `FireBehaviourPredictor`, `ScopedFirePredictionSink`, `IFirePredictionSink` |
| Codec | `FirePredictionBinaryCodec::serialize_result()`, `deserialize_result()` (`"FVFP"` magic `0x46564650U` + FNV-1a), `to_json()` |
| Digital Twin Adapter | `firevision::building_state::BsmFirePredictionBridge` |

---

## 4. Thread Safety, Memory & Performance Characteristics

- **Ownership & Thread Safety:** Both `FireBehaviourPredictor` and `BsmFirePredictionBridge` satisfy `core::kIsSingleOwnerNonCopyable`. `FireBehaviourPredictor::predict()` operates strictly over stack/local per-call simulation arrays under read-copied config, allowing lock-free parallel predictions across threads; `notify_sinks()` executes outside `sink_mutex_`.
- **Bounded Execution:** Hard limits (`max_compartments = 4096U`, `max_openings = 16384U`, out-of-line bounded copies) enforce deterministic CPU/memory footprints for QNX SDP 8.0.
- **Measured Performance (macOS host, `-O2 -std=c++17`):** Multi-threaded stress across 100 full 300-second 4-horizon predictions (1,200 simulated compartments across 4 threads) averaged **`145,090.0 ns`** (`~145 us` per 4-horizon building forecast).

---

## 5. Verification & Handoff

See [phase-3.4-completion.md](../verification/phase-3.4-completion.md) for sanitizer verification, full C++17 unit test results, and remaining open gates. Ready to proceed to **Phase 3.5 — Occupancy Intelligence** upon explicit user approval.
