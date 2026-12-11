# Phase 3.7 — AI Risk Assessment Engine

**Module:** `shared/sensors/` (`firevision_sensors`, namespace `firevision::sensors`)  
**Upstream Layer Dependencies:** `core`, `time`, `domain`, `geometry`, `serialization`, `sensors` (Fusion 3.3, Fire Prediction 3.4, Occupancy 3.5, Hazard 3.6)  
**Downstream Dependency Isolation:** Strictly preserves `Units -> Geometry -> Domain -> Shared -> Services -> Applications`. `AiRiskAssessmentEngine` attaches via `IHazardEngineSink`, `IFirePredictionSink`, `IOccupancyIntelligenceSink`, and `IFusionOutputSink` without touching `WorldStateManager` dispatch/mission boundaries.

---

## 1. Architecture Design & Folder Layout

Phase 3.7 infers operational incident severity, tactical priority tiers, overall threat levels, clinical medical risk & triage grades, recommended actions, resource requirements, constrained resource allocations (with mutual-aid shortfall escalation), and role-targeted command suggestions.

```text
shared/sensors/
├── include/firevision/sensors/
│   ├── ai_risk_types.hpp    # ThreatLevel, IncidentSeverityClass, TacticalPriorityTier,
│   │                        # RecommendedActionKind, EmergencyResourceKind, ResourceRequirement,
│   │                        # ResourceAllocationItem, AvailableResourcePool, MedicalRiskAssessment,
│   │                        # CommandSuggestion, RoomRiskAssessment, BuildingRiskAssessment,
│   │                        # IAiRiskAssessmentSink, AiRiskBinaryCodec ("FVRA" + FNV-1a)
│   ├── ai_risk_engine.hpp   # ScopedAiRiskSink, AiRiskAssessmentEngine
│   └── sensors.hpp          # Umbrella header including AI risk headers
└── src/
    ├── ai_risk_types.cpp    # Bounded vector copies, FVRA binary + JSON serialization
    └── ai_risk_engine.cpp   # Multi-factor triage, action rule tree, priority allocator, commands
```

---

## 2. Inference Pipeline & Rule Precedence

```mermaid
flowchart LR
  Haz["HazardEngine (3.6)"] -->|"IHazardEngineSink"| AI["AiRiskAssessmentEngine"]
  Pred["FireBehaviourPredictor (3.4)"] -->|"IFirePredictionSink"| AI
  Occ["OccupancyIntelligenceEngine (3.5)"] -->|"IOccupancyIntelligenceSink"| AI
  Fus["SensorFusionEngine (3.3)"] -->|"IFusionOutputSink"| AI
  AI --> Med["Medical Risk & Clinical Triage"]
  AI --> Act["Rule-Tree Action & Priority"]
  AI --> Alloc["Priority Resource Allocator + Shortfalls"]
  AI --> Cmd["Role-Targeted Command Suggestions"]
  Med & Act & Alloc & Cmd --> Sink["IAiRiskAssessmentSink / Codec (FVRA)"]
```

```mermaid
flowchart TD
  Start["Evaluate Room Risk"] --> S1{"Stalled Occupants + Hazard >= 0.30?"}
  S1 -- Yes --> A1["DeploySearchAndRescue (CriticalLifeSafety)"]
  S1 -- No --> S2{"Explosion >= 0.65?"}
  S2 -- Yes --> A2["HazardousExplosionStandBack"]
  S2 -- No --> S3{"Collapse >= 0.60?"}
  S3 -- Yes --> A3["EstablishCollapsePerimeter"]
  S3 -- No --> S4{"High Medical Risk / Vulnerable?"}
  S4 -- Yes --> A4["MedicalTriageAndExtract"]
  S4 -- No --> S5{"Flood + Live Electrical Fault?"}
  S5 -- Yes --> A5["IsolateElectricalAndUtilities"]
  S5 -- No --> S6{"Severe Heat / Active Fire?"}
  S6 -- Yes --> A6["ExecuteMassEvacuation / SuppressFire"]
```

- **Medical Risk & Triage:** Computes thermal burn risk, smoke inhalation toxicity, CO poisoning risk, crush/blast trauma, and vulnerable population exposure to assign triage grades (`NONE`, `GREEN`, `YELLOW`, `RED`, `IMMEDIATE_MASS_CASUALTY`).
- **Resource Allocation & Shortfall Escalation:** Ranks all per-room `ResourceRequirement` items from `CriticalLifeSafety` down to `Routine`, allocates units greedily from `AvailableResourcePool`, labels assigned crews (`RESCUE-1`, `MED-1`, `ENG-1`, `HAZMAT-1`, `UTIL-1`), records `unmet_resource_shortfalls`, and issues automatic Mutual Aid dispatch commands when resources saturate.
- **Commander Decisions:** Produces prioritized `CommandSuggestion` records routed to `IncidentCommander`, `SafetyOfficer`, `RescueLead`, `MedicalLead`, and `UtilityOps` with response deadlines (`urgency_window_s`).

---

## 3. Public APIs

| Component | Key Public Symbols |
|---|---|
| Risk Contracts | `ThreatLevel`, `IncidentSeverityClass`, `TacticalPriorityTier`, `RecommendedActionKind`, `EmergencyResourceKind`, `ResourceRequirement`, `ResourceAllocationItem`, `AvailableResourcePool`, `MedicalRiskAssessment`, `CommandSuggestion`, `RoomRiskAssessment`, `BuildingRiskAssessment`, `AiRiskEngineConfig`, `AiRiskEngineMetrics` |
| Inference Engine & Sinks | `AiRiskAssessmentEngine` (`IHazardEngineSink`, `IFirePredictionSink`, `IOccupancyIntelligenceSink`, `IFusionOutputSink`), `ScopedAiRiskSink`, `IAiRiskAssessmentSink` |
| Codec | `AiRiskBinaryCodec::serialize_assessment()`, `deserialize_assessment()` (`"FVRA"` magic `0x46565241U` + FNV-1a), `to_json()` |

---

## 4. Thread Safety, Memory & Measured Performance

- **Concurrency & Lifetime:** `AiRiskAssessmentEngine` enforces `core::kIsSingleOwnerNonCopyable`. Upstream state caches synchronize under `mutex_`, latency telemetry under `latency_mutex_`, and `notify_sinks()` executes cleanly outside locks.
- **Measured Performance (macOS host, `-O2 -std=c++17`):** Multi-threaded concurrent stress across 4 threads evaluating 200 full 32-room building assessments (6,400 room risk inferences + resource allocations + commands) averaged **`216,892.7 ns`** (`~217 us` per building decision cycle).

---

## 5. Verification & Handoff

See [phase-3.7-completion.md](../verification/phase-3.7-completion.md) for sanitizer verification, full C++17 suite results, and pending QNX/static-analysis gates. Ready to proceed to **Phase 3.8 — Firefighter Digital Twin** upon user approval.
