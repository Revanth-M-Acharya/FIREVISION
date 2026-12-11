# Phase 3.3 — Sensor Fusion Engine

**Modules:**
- `shared/sensors/` (`firevision_sensors`, namespace `firevision::sensors`)
- `qnx/building-state/` (`firevision_building_state`, namespace `firevision::building_state` — digital twin sink adapter `BsmFusionSink`)

**Upstream Layer Dependencies:** `core`, `events`, `time`, `domain`, `geometry`, `units`, `serialization`, `sensors`  
**Downstream Dependency Isolation:** `shared/sensors` remains completely independent of `qnx/*`, `gateway/*`, `frontend/*`, and `simulation/*`. Digital twin state projection into `WorldStateManager` enters solely through the abstract `IFusionOutputSink` interface implemented by `BsmFusionSink`.

---

## 1. Architecture Design & Folder Layout

Phase 3.3 adds real-time multi-sensor fusion across all 25 supported sensor modalities, transforming heterogeneous raw readings into probability, confidence, reliability, quality, conflict diagnostics, false-alarm suppression, missing-data degradation metrics, and uncertainty bounds before feeding the Digital Twin and downstream intelligence layers.

```text
shared/sensors/
├── include/firevision/sensors/
│   ├── sensor_fusion_types.hpp   # FusionHypothesisKind, FusionQualityLevel, ConflictResolutionStrategy,
│   │                             # MissingDataPolicy, FalseAlarmAssessment, UncertaintyEstimate,
│   │                             # FusedAssessment, FusionZoneSummary, IFusionOutputSink,
│   │                             # FusionBinaryCodec ("FVSF" + FNV-1a checksum) + JSON exporter
│   ├── sensor_fusion_engine.hpp  # SensorEvidenceNormalizer, ScopedFusionSink, SensorFusionEngine
│   └── sensors.hpp               # Umbrella header including fusion headers
└── src/
    ├── sensor_fusion_types.cpp   # Out-of-line bounded copies, FVSF binary codec, JSON serializer
    └── sensor_fusion_engine.cpp  # 25-modality normalization, Bayesian/Dempster-Shafer fusion,
                                  # conflict/outlier handling, false-alarm & uncertainty models

qnx/building-state/
├── include/firevision/building_state/
│   └── bsm_fusion_sink.hpp       # BsmFusionSink : public sensors::IFusionOutputSink
└── src/
    └── bsm_fusion_sink.cpp       # Updates WorldStateManager EnvironmentalZoneCondition & HazardRegion
```

---

## 2. Fusion Data Flow & Sequence

```mermaid
flowchart LR
  Mgr["UniversalSensorManager"] --> Pub["UniversalSensorBusPublisher"]
  Pub -->|"SensorEvent"| Bus["SensorEventBus"]
  Bus -->|"ISensorBusSubscriber"| Norm["SensorEvidenceNormalizer (25 types)"]
  Norm --> Eng["SensorFusionEngine"]
  Eng -->|"Log-Odds / Dempster-Shafer / Max / Median"| Diag["Conflict + False Alarm + Missing + Uncertainty"]
  Diag --> Sum["FusionZoneSummary (5 Hypotheses)"]
  Sum -->|"IFusionOutputSink"| Twin["BsmFusionSink"]
  Twin -->|"ZoneCondition + HazardRegion"| WSM["WorldStateManager"]
  Sum --> Codec["FusionBinaryCodec (FVSF)"]
```

```mermaid
sequenceDiagram
  participant Bus as SensorEventBus
  participant Eng as SensorFusionEngine
  participant Norm as SensorEvidenceNormalizer
  participant Sink as BsmFusionSink
  participant BSM as WorldStateManager

  Bus->>Eng: on_sensor_event(SensorEvent)
  Eng->>Norm: normalize_activation() & sensor_reliability()
  Norm-->>Eng: activation [0,1], reliability [0,1]
  Eng->>Eng: compute_summary_locked() (5 hypotheses + uncertainty)
  Eng->>Sink: on_fusion_updated(FusionZoneSummary)
  Sink->>BSM: update_zone_condition(Inferred / Conflicting)
  Sink->>BSM: update_hazard_region(Fire / Smoke)
  Eng-->>Bus: DeliveryAck(accepted=true)
```

---

## 3. Hypotheses, Conflict Resolution, False Alarm & Uncertainty Models

```mermaid
stateDiagram-v2
  [*] --> Normalize: "Calibrated Sample -> [0,1]"
  Normalize --> Corroborate: "Group by FusionScopeKey (B/F/Z/R)"
  Corroborate --> ConflictCheck: "Weighted Variance + Median Outlier Z-Test"
  ConflictCheck --> FalseAlarmGate: "Steam / Single-Spike / OutOfRange / Stale Check"
  FalseAlarmGate --> UncertaintyBounds: "Epistemic + Aleatoric + 95% CI"
  UncertaintyBounds --> EmitSummary: "Notify IFusionOutputSink"
```

- **Five Evaluated Hypotheses (`FusionHypothesisKind`):**
  1. `FireIgnition`: combines `Smoke`, `Temperature`, `Heat`, `Flame`, `ThermalCamera`, `RgbCamera`, `CO`, `Gas`, `FireAlarm`, `Sprinkler`, `CO2`.
  2. `SmokeSpread`: combines `Smoke`, `CO`, `CO2`, `RgbCamera`, `HVAC`, `Ventilation` (plus room thermal/flame cross-corroboration).
  3. `EvacuationNeed`: couples hazard indicators (`Smoke`, `Flame`, `CO`, `Heat`, `Temperature`, `FireAlarm`, `ManualSwitch`) with occupancy (`Occupancy`, `Radar`, `Motion`) and egress state (`Door`, `Elevator`). Clear occupied rooms stay below threshold; hazard + occupants + closed doors escalate immediately to `Critical`.
  4. `OccupancyPresence`: fuses `Occupancy`, `Radar`, `Motion`, `ThermalCamera`, `RgbCamera`, `CO2`, `Door`.
  5. `StructuralThermalRisk`: fuses `Heat`, `Temperature`, `ThermalCamera`, `Sprinkler`, `Water`, `Pressure`, `Power`, `UPS`.
- **Conflict Resolution Strategies (`ConflictResolutionStrategy`):**
  - `ReliabilityWeightedBayesian` (default): reliability- and relevance-weighted log-odds combination with outliers automatically downweighted to `0.10x`.
  - `DempsterShaferBelief`: Dempster's combination rule over `{True, False, Ignorance}` with pignistic transform `BetP(T)`.
  - `ConservativeSafetyMax`: worst-case maximum across non-faulted, non-stale, reliable sensors.
  - `MedianConsensus`: true statistical median across healthy contributors (averaging center pair on even counts).
- **False Alarm Suppression (`FalseAlarmReason`):**
  Flags and caps uncorroborated spikes (`SingleSensorSpikeWithoutCorroboration`, `UnconfirmedManualTest`), steam/condensation patterns (`SteamOrHumidityInterference`: elevated Smoke + Humidity >= 80%RH + ambient temperature), faulted/out-of-range readings (`OutOfRangeOrFaulted`), and stale-only data (`StaleOnlyEvidence`), while clearing transient bursts cleanly (`TransientBurstCleared`).
- **Missing Data & Uncertainty Quantification:**
  Computes `expected_modalities`, `observed_modalities`, `missing_modalities`, `missing_ratio`, `degraded_mode`, decomposes `epistemic_uncertainty` (missingness + conflict + low sample diversity) vs `aleatoric_uncertainty` (weighted variance + inverse reliability), and emits `credible_interval_low` / `credible_interval_high`.

---

## 4. Public APIs

| Component | Key Public Symbols |
|---|---|
| Data Contracts | `FusionHypothesisKind`, `FusionQualityLevel`, `ConflictResolutionStrategy`, `MissingDataPolicy`, `FalseAlarmReason`, `FusionScopeKey`, `SensorEvidenceObservation`, `FusedSourceAttribution`, `ConflictDiagnostics`, `FalseAlarmAssessment`, `MissingDataDiagnostics`, `UncertaintyEstimate`, `FusedAssessment`, `FusionZoneSummary`, `FusionEngineConfig`, `FusionEngineMetrics` |
| Normalization & Engine | `SensorEvidenceNormalizer`, `ScopedFusionSink`, `SensorFusionEngine`, `IFusionOutputSink` |
| Serialization | `FusionBinaryCodec::serialize_summary()`, `deserialize_summary()` (`"FVSF"` magic `0x46565346U` + FNV-1a), `to_json()` |
| Digital Twin Adapter | `firevision::building_state::BsmFusionSink` |

---

## 5. Thread Safety, Memory & Measured Performance

- **Concurrency & Lock Isolation:** `SensorFusionEngine` protects state maps under `mutex_`, sink registry under `sink_mutex_`, and latency counters under `latency_mutex_`. `notify_sinks()` copies the active sink snapshot under `sink_mutex_` and invokes callbacks completely outside locks to prevent callback deadlocks. `core::kIsSingleOwnerNonCopyable` is statically asserted on both `SensorFusionEngine` and `BsmFusionSink`.
- **Bounded Collections & GCC 12 Safety:** Out-of-line copy constructors and bounded vector copies prevent GCC 12 `-Werror=alloc-size-larger-than` false positives on QNX SDP 8.0. Scope maps enforce `max_scopes` and `max_sensors_per_scope`, and `prune_stale()` bounds inactive sensors.
- **Measured Local Latency:** Across 1,600 concurrent asynchronous events (8,000 hypothesis evaluations) on Apple Silicon host under strict `-O2 -std=c++17`, mean per-zone 5-hypothesis fusion latency measured **`1,466.8 ns`** (`~1.47 us`).

---

## 6. Verification & Handoff

See [phase-3.3-completion.md](../verification/phase-3.3-completion.md) for sanitizer runs, unit/integration verification, and open gates. Ready to proceed to **Phase 3.4 — Fire Behaviour Prediction** upon user approval.
