# Phase 2.9 — Architecture Improvements

**Status:** Phase 2.9 Architecture Hardening & Production Readiness Complete (Host Verified; QNX SDP 8.0 Open Gate)  
**Baseline:** Frozen Phase 0–2 Module Hierarchy (`Units -> Geometry -> Domain -> Shared -> Services -> App`)

## 1. Objective

Phase 2.9 transforms the Phase 2 Building State Engine into a production-ready platform capable of supporting Phase 3 AI Perception, Sensor Fusion, Mission Orchestration Core (MOC), Digital Twin, Black Box, and QNX Neutrino services **without changing folder layout, renaming modules, introducing new architecture layers, or breaking existing public interfaces**.

## 2. Summary of Hardening Upgrades

| Sub-Phase | Capability | Module(s) Hardened | Guide |
|---|---|---|---|
| **2.9.1** | Versioned JSON Building Import Pipeline (`1.0.0`) + IFC/BIM/CAD/DXF placeholders | `qnx/building-state` | [Import Pipeline](import-pipeline.md) |
| **2.9.2** | Priority-bucketed `EventBus`, bounded queues, 4 backpressure policies, RAII subscriptions | `shared/events` | [Event Bus](event-bus.md) |
| **2.9.3** | KD-Tree, QuadTree, Octree, Grid Index, Bounding Volume, LRU `SpatialCache`, auto-selection | `shared/spatial`, `qnx/building-state` | [Spatial Index](spatial-index.md) |
| **2.9.4** | First-class `TimeSyncMetadata`, `SimulationClock`, `RealClock`, `ReplayClock`, `QnxClock` | `shared/time`, `qnx/building-state` | [Delta Engine](delta-engine.md#5-first-class-time-synchronization-contract) |
| **2.9.5** | Incremental `BuildingStateDelta`, binary encoder/decoder, validator, conflict-aware merger & rollback | `qnx/building-state` | [Delta Engine](delta-engine.md) |
| **2.9.6** | Formal single-owner `OwnershipContract`, compile-time non-copyable checks, acyclic lock hierarchy | `shared/core`, `qnx/building-state`, `shared/*` | [Thread Ownership](thread-ownership.md) |
| **2.9.7** | Measurement-only `PerformanceProfiler`, `ScopedProfile`, RSS/CPU/allocation hooks | `shared/diagnostics` | [Performance Guide](../development/performance-guide.md) |
| **2.9.8** | Mega-building stress testing (`100` floors, `5,000` rooms, `50,000` occupants, `10,000` sensors, `2M` events) | `qnx/building-state`, `tests/unit` | [Phase 2.9.8 Architecture](phase-2.9.8-stress-testing.md) |

## 3. End-to-End Hardened BSM Runtime Architecture

```mermaid
flowchart TB
  Json["building.json (Contract 1.0.0)"] --> Importer["BuildingImporter & ImportValidator"]
  Importer --> StaticDM["StaticBuildingDigitalModel"]
  StaticDM --> WSM["WorldStateManager (Single Owner under mutex_)"]

  subgraph Time["shared/time (Phase 2.9.4)"]
    Clocks["SimulationClock | RealClock | ReplayClock | QnxClock"] --> Sync["ClockSynchronizer & SynchronizedTimeProvider"]
    Sync --> Meta["TimeSyncMetadata"]
  end

  Meta --> WSM
  WSM --> Trackers["DynamicBuildingStateTracker | SensorRegistry | EnvironmentModelTracker"]
  WSM --> Delta["DeltaEncoder / DeltaDecoder / DeltaMerger\n(Full + Delta Snapshots)"]
  WSM -->|"Non-blocking enqueue"| Bus["EventBus (shared/events)\nO(1) Priority BoundedEventQueue + Backpressure"]

  WSM --> Snap["Immutable WorldStateSnapshot"]
  Snap --> Query["BuildingQueryEngine\n(AdaptiveSpatialIndex + SpatialCache)"]
  Query --> Phase3["Ready for Phase 3:\nSensor Fusion, AI Perception, MOC, Black Box"]

  Prof["PerformanceProfiler (shared/diagnostics)"] -.->|"Measures Latency, CPU, RSS, Allocs"| Query
  Prof -.-> Bus
  Prof -.-> Delta
```

## 4. Production Guarantees

1. **Zero Unbounded Growth in Hot Paths:** `BoundedEventQueue`, `SpatialCache` (`capacity = 512`), `kMaxDeltaHistoryEntries = 512U`, `kMaxUpdateTimeHistory = 1024U`, and `kDefaultMaxProfileSamples = 8192U` enforce deterministic memory envelopes.
2. **Deterministic Diffs & Import:** Canonical ID sorting in `BuildingImporter`, O(1) priority FIFO in `BoundedEventQueue`, `SimulationClock`/`ReplayClock`, and binary-checksummed `BuildingStateDelta` transitions preserve reproducibility.
3. **Deadlock-Free Single Ownership:** Strict acyclic lock ordering plus outside-of-lock `EventBus` subscriber callbacks and disk persistence eliminates lock inversion.
4. **QNX SDP 8.0 Alignment:** Uses portable standard C++17 (active build baseline) / C++20-compatible constructs and POSIX primitives (`clock_gettime` under `__QNXNTO__`, `getrusage`), with zero Linux-only `/proc` or Windows APIs.
