# Phase 3.5 — Occupancy Intelligence

**Modules:**
- `shared/sensors/` (`firevision_sensors`, namespace `firevision::sensors`)
- `qnx/building-state/` (`firevision_building_state`, namespace `firevision::building_state` — digital twin sync adapter `BsmOccupancyBridge`)

**Upstream Layer Dependencies:** `core`, `time`, `domain`, `geometry`, `serialization`, `sensors`  
**Downstream Dependency Isolation:** `shared/sensors` preserves strict unidirectional isolation (`Units -> Geometry -> Domain -> Shared -> Services -> Applications`) with zero dependency on `qnx/*`. `BsmOccupancyBridge` subscribes to `IOccupancyIntelligenceSink` inside `qnx/building-state` to project live tracked personnel into `WorldStateManager`.

---

## 1. Architecture Design & Folder Layout

Phase 3.5 adds multi-role personnel and responder situational awareness across **8 categories** (`People`, `Firefighter`, `Visitor`, `Disabled`, `Child`, `Patient`, `Security`, `Maintenance`), tracking position, movement classification, smoothed 3D velocity, bounded trajectory history, egress destination, ETA, confidence decay, and predicted future positions (`10s`, `30s`, `60s`).

```text
shared/sensors/
├── include/firevision/sensors/
│   ├── occupancy_types.hpp                 # TrackedPersonRole (8 roles), MovementState,
│   │                                       # Velocity3D, TrackedTrajectorySample,
│   │                                       # PredictedTrajectoryPoint, TrackedEntityRecord,
│   │                                       # ZoneOccupancySnapshot, OccupancyIntelligenceSnapshot,
│   │                                       # IOccupancyIntelligenceSink, OccupancyBinaryCodec ("FVOI")
│   ├── occupancy_intelligence_engine.hpp   # ScopedOccupancySink, OccupancyIntelligenceEngine
│   └── sensors.hpp                         # Umbrella header including occupancy headers
└── src/
    ├── occupancy_types.cpp                 # Kinematics helpers, bounded copies, FVOI binary + JSON
    └── occupancy_intelligence_engine.cpp   # Track association, alpha-beta filter, destination & ETA,
                                            # stall/trapped detection, SensorEventBus subscriber

qnx/building-state/
├── include/firevision/building_state/
│   └── bsm_occupancy_bridge.hpp            # BsmOccupancyBridge : public IOccupancyIntelligenceSink
└── src/
    └── bsm_occupancy_bridge.cpp            # Seeds exits from static model & syncs WorldStateManager
```

---

## 2. Tracking Pipeline & State Model

```mermaid
flowchart LR
  Bus["SensorEventBus (Radar / Occupancy / Motion)"] -->|"ISensorBusSubscriber"| Eng["OccupancyIntelligenceEngine"]
  Direct["Responder / Badge Telemetry"] -->|"ingest_observation()"| Eng
  Exits["Static Model Exits"] -->|"seed_exits()"| Eng
  Eng -->|"Nearest-Neighbor + alpha-beta Velocity"| Track["TrackedEntityRecord (Position, Velocity, History)"]
  Track -->|"Destination + ETA + 10s/30s/60s"| Pred["Trajectory Prediction & Priority Score"]
  Pred -->|"IOccupancyIntelligenceSink"| Bridge["BsmOccupancyBridge"]
  Bridge -->|"Occupant / Firefighter Dynamic State"| WSM["WorldStateManager"]
  Pred --> Codec["OccupancyBinaryCodec (FVOI)"]
```

```mermaid
stateDiagram-v2
  [*] --> Stationary: "Initial detection (speed < 0.15 m/s)"
  Stationary --> Moving: "speed >= 0.15 m/s"
  Moving --> Evacuating: "Heading toward egress destination"
  Moving --> Ascending: "vz >= 0.15 m/s"
  Moving --> Descending: "vz <= -0.15 m/s"
  Stationary --> Stalled: "Idle past stall_timeout"
  Moving --> Trapped: "trapped_flag == true"
  Evacuating --> ExitedBuilding: "mark_exited()"
```

- **Data Association & Kinematics:** Explicit `track_id` updates map directly; anonymous detections (`track_id = 0`) match nearest active tracks on the same floor and role within `association_radius_m` using motion-extrapolated proximity. $\alpha$-$\beta$ smoothing estimates `Velocity3D`, `speed_m_per_s`, `heading_deg`, and cumulative `distance_traveled_m`.
- **Vulnerability & Priority Scoring:** Classifies `Disabled`, `Child`, and `Patient` as `requires_assistance = true` (`baseline_evacuation_speed_m_per_s` scaled to `0.45–0.90 m/s`), escalating `evacuation_priority_score` when stalled (`+0.15`) or trapped (`>= 0.96`).
- **Destination & Multi-Horizon Projection:** Resolves explicit room/exit targets or infers the nearest passable exit via Euclidean distance (same-floor preference), computing `estimated_eta_s` and projected positions at `10s`, `30s`, and `60s` with decaying confidence and growing uncertainty radius.
- **Digital Twin Synchronization:** `BsmOccupancyBridge` routes non-firefighter records to `WorldStateManager::apply_occupant_update` (propagating `mobility_impaired` and `estimated_count`) and responder tracks to `WorldStateManager::apply_firefighter_update` (`callsign` and `FirefighterDutyStatus`).

---

## 3. Public APIs

| Component | Key Public Symbols |
|---|---|
| Person & Kinematics Contracts | `TrackedPersonRole` (`People`, `Firefighter`, `Visitor`, `Disabled`, `Child`, `Patient`, `Security`, `Maintenance`), `is_vulnerable_role()`, `baseline_evacuation_speed_m_per_s()`, `MovementState`, `Velocity3D`, `TrackedTrajectorySample`, `PredictedTrajectoryPoint`, `ExitTarget`, `OccupancyObservationInput`, `TrackedEntityRecord`, `ZoneOccupancySnapshot`, `OccupancyIntelligenceSnapshot`, `OccupancyEngineConfig`, `OccupancyEngineMetrics` |
| Engine & Sinks | `OccupancyIntelligenceEngine` (`ISensorBusSubscriber`), `ScopedOccupancySink`, `IOccupancyIntelligenceSink` |
| Codec | `OccupancyBinaryCodec::serialize_snapshot()`, `deserialize_snapshot()` (`"FVOI"` magic `0x46564F49U` + FNV-1a), `to_json()` |
| Digital Twin Adapter | `firevision::building_state::BsmOccupancyBridge` |

---

## 4. Thread Safety, Memory & Measured Performance

- **Concurrency & Lifetime:** `OccupancyIntelligenceEngine` and `BsmOccupancyBridge` are non-copyable (`core::kIsSingleOwnerNonCopyable`). Track mutations execute under `mutex_`, latency telemetry under `latency_mutex_`, and `notify_sinks()` runs strictly outside locks using a copied sink vector.
- **Bounded Footprints:** Trajectory `history` caps per track at `max_history_per_track` (`64`), global tracks cap at `max_tracks` (`65536`), `prune_stale()` reclaims stale tracks past `stale_horizon`, and out-of-line bounded copies maintain QNX GCC 12 safety.
- **Measured Performance (macOS host, `-O2 -std=c++17`):** Multi-threaded concurrent stress across 4 threads executing 1,000 updates over 20 active tracks averaged **`28,703.0 ns`** (`~28.7 us` per update including zone aggregation and sink broadcast).

---

## 5. Verification & Handoff

See [phase-3.5-completion.md](../verification/phase-3.5-completion.md) for sanitizer verification, full unit suite status, and pending QNX gates. Ready to proceed to **Phase 3.6 — Hazard Engine** upon explicit user approval.
