# Phase 3.6 — Hazard Engine

**Modules:**
- `shared/sensors/` (`firevision_sensors`, namespace `firevision::sensors`)
- `qnx/building-state/` (`firevision_building_state`, namespace `firevision::building_state` — unified intelligence bridge `BsmHazardBridge`)

**Upstream Layer Dependencies:** `core`, `time`, `domain`, `geometry`, `serialization`, `sensors`  
**Downstream Dependency Isolation:** `shared/sensors` keeps strict unidirectional isolation (`Units -> Geometry -> Domain -> Shared -> Services -> Applications`) with zero dependency on `qnx/*`. `BsmHazardBridge` aggregates static geometry, door states, utility sensors, Phase 3.3 fusion summaries, Phase 3.4 spread forecasts, and Phase 3.5 occupancy state from `WorldStateManager` into `HazardEngine`.

---

## 1. Architecture Design & Folder Layout

Phase 3.6 fuses physical measurements, utility faults, spread predictions, and occupant presence so **every room** in the building receives all 13 deterministic safety and risk indicators (`Heat Score`, `Smoke Score`, `CO Score`, `Visibility`, `Collapse Risk`, `Electrical Risk`, `Explosion Risk`, `Water Risk`, `Occupancy Risk`, `Firefighter Risk`, `Hazard Score`, `Safety Score`, `Evacuation Score`).

```text
shared/sensors/
├── include/firevision/sensors/
│   ├── hazard_engine_types.hpp   # RoomHazardSeverity, RoomHazardInput, RoomHazardAssessment (13 scores),
│   │                             # BuildingHazardSnapshot, HazardEngineConfig, HazardEngineMetrics,
│   │                             # IHazardEngineSink, HazardBinaryCodec ("FVHE" + FNV-1a)
│   ├── hazard_engine.hpp         # ScopedHazardSink, HazardEngine
│   └── sensors.hpp               # Umbrella header including hazard engine headers
└── src/
    ├── hazard_engine_types.cpp   # Out-of-line bounded copies, FVHE binary + JSON codec
    └── hazard_engine.cpp         # Coupled physical/utility/occupancy/responder scoring engine

qnx/building-state/
├── include/firevision/building_state/
│   └── bsm_hazard_bridge.hpp     # BsmHazardBridge (ISensorBusSubscriber + Fusion/Prediction/Occupancy sinks)
└── src/
    └── bsm_hazard_bridge.cpp     # Builds per-room RoomHazardInput from WorldStateManager & triggers HazardEngine
```

---

## 2. Data Flow & Multi-Domain Coupling

```mermaid
flowchart LR
  Util["SensorEventBus (Gas / Water / Power / UPS / Pressure / Sprinkler)"] --> Bridge["BsmHazardBridge"]
  Fus["SensorFusionEngine (3.3)"] --> Bridge
  Pred["FireBehaviourPredictor (3.4)"] --> Bridge
  Occ["OccupancyIntelligenceEngine (3.5)"] --> Bridge
  WSM["WorldStateManager (Geometry + Doors + Env)"] --> Bridge
  Bridge -->|"vector<RoomHazardInput>"| Engine["HazardEngine::evaluate_building()"]
  Engine -->|"13 Scores per Room + Tenability + Severity"| Snap["BuildingHazardSnapshot"]
  Snap --> Sink["IHazardEngineSink / Codec (FVHE)"]
```

```mermaid
stateDiagram-v2
  [*] --> Safe: "hazard_score < 0.12"
  Safe --> Advisory: "0.12 <= hazard_score < 0.30"
  Advisory --> Warning: "0.30 <= hazard_score < 0.55"
  Warning --> Severe: "0.55 <= hazard_score < 0.78"
  Severe --> Critical: "hazard_score >= 0.78 or !tenable"
  Critical --> Unsurvivable: "!tenable and hazard_score >= 0.88"
```

- **Physical & Utility Dimensions:** Combines measured and predicted (`1m` horizon) thermal stress (`Heat Score`), optical extinction (`Smoke Score`, `Visibility` in meters and normalized risk), toxic `CO Score`, extreme thermal/pressure weakening (`Collapse Risk`), live power + water ingress / faulted UPS (`Electrical Risk`), LEL gas + ignition/blast pressure (`Explosion Risk`), and pipe/flood vs sprinkler water (`Water Risk`).
- **Human & Responder Exposure:** Couples local hazard with present/vulnerable/stalled occupants and blocked egress (`Occupancy Risk`), interior attack dangers (`Firefighter Risk`), overall weighted threat peak (`Hazard Score`), complementary margin (`Safety Score`), and arrival-time urgency (`Evacuation Score`).

---

## 3. Public APIs

| Component | Key Public Symbols |
|---|---|
| Hazard Contracts | `RoomHazardSeverity`, `RoomHazardInput`, `RoomHazardAssessment`, `BuildingHazardSnapshot`, `HazardEngineConfig`, `HazardEngineMetrics` |
| Engine & Sinks | `HazardEngine` (`assess_room`, `evaluate_building`, `latest_snapshot`, `unsafe_rooms`, `top_evacuation_priorities`), `ScopedHazardSink`, `IHazardEngineSink` |
| Codec | `HazardBinaryCodec::serialize_snapshot()`, `deserialize_snapshot()` (`"FVHE"` magic `0x46564845U` + FNV-1a), `to_json()` |
| Digital Twin Adapter | `firevision::building_state::BsmHazardBridge` |

---

## 4. Thread Safety, Memory & Measured Performance

- **Ownership & Thread Safety:** `HazardEngine` and `BsmHazardBridge` enforce `core::kIsSingleOwnerNonCopyable`. Room scoring is stateless against `HazardEngineConfig`, `latest_snapshot_` updates under `mutex_`, and `notify_sinks()` executes cleanly outside locks.
- **Measured Performance (macOS host, `-O2 -std=c++17`):** Multi-threaded concurrent evaluation across 4 threads computing 200 building snapshots over 64 rooms (12,800 room assessments) averaged **`177,263.3 ns`** (`~177 us` per 64-room building snapshot, `~2.8 us/room`).

---

## 5. Verification & Handoff

See [phase-3.6-completion.md](../verification/phase-3.6-completion.md) for sanitizer verification, full C++17 suite results, and open QNX/static-analysis gates. Ready to proceed to **Phase 3.7 — AI Risk Assessment Engine** upon user approval.
