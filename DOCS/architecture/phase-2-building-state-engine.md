# Phase 2 — Building State Engine Architecture Overview

**Status:** Phase 2 Host Implementation Complete; QNX Target Verification Open  
**Module:** `qnx/building-state/` (`firevision_building_state_lib`, `BuildingStateService`)  
**Public Umbrella Header:** `qnx/building-state/include/firevision/building_state/building_state_engine.hpp`

## 1. Sub-phase Map

| Sub-phase | Component | Architecture Doc |
|---|---|---|
| 2.1.1 | `BuildingIdentity`, `BuildingIdentityValidator`, `BuildingIdentitySerializer` | [phase-2.1.1-building-identity.md](phase-2.1.1-building-identity.md) |
| 2.1.2 | `FloorModel`, `FloorCollection`, `FloorCollectionValidator`, `FloorCollectionSerializer` | [phase-2.1.2-floors.md](phase-2.1.2-floors.md) |
| 2.1.3 | `RoomModel`, `RoomCollection`, `RoomCollectionValidator`, `RoomCollectionSerializer` | [phase-2.1.3-rooms.md](phase-2.1.3-rooms.md) |
| 2.1.4 | `CorridorModel`, `DoorModel`, `WindowModel`, `StaircaseModel`, `ElevatorModel`, `ExitModel` | [phase-2.1.4-infrastructure.md](phase-2.1.4-infrastructure.md) |
| 2.1.5 | `ZoneModel`, `ZoneCollection`, `ZoneCollectionValidator`, `ZoneCollectionSerializer` | [phase-2.1.5-zones.md](phase-2.1.5-zones.md) |
| 2.1.6 | `BuildingGraph`, `BuildingGraphBuilder`, `BuildingGraphSerializer` | [phase-2.1.6-building-graph.md](phase-2.1.6-building-graph.md) |
| 2.1.7 | `StaticBuildingModel`, `StaticBuildingValidator`, `StaticValidationReport` | [phase-2.1.7-validation.md](phase-2.1.7-validation.md) |
| 2.1.8 | `StaticBuildingDigitalModel`, `StaticBuildingDigitalModelFactory`, `StaticBuildingDigitalModelSerializer` | [phase-2.1-static-building-model.md](phase-2.1-static-building-model.md) |
| 2.2 | `DynamicBuildingStateTracker`, `DynamicBuildingStateSnapshot` | [phase-2.2-dynamic-building-state.md](phase-2.2-dynamic-building-state.md) |
| 2.3 | `SensorRegistry`, `RawSensorMeasurement`, `SensorRegistrationRecord` | [phase-2.3-sensor-layer.md](phase-2.3-sensor-layer.md) |
| 2.4 | `EnvironmentModelTracker`, `EnvironmentalZoneCondition`, `HazardRegion` | [phase-2.4-environment-model.md](phase-2.4-environment-model.md) |
| 2.5 | `WorldStateManager`, `WorldStateSnapshot` | [phase-2.5-world-state-manager.md](phase-2.5-world-state-manager.md) |
| 2.6 | `BuildingQueryEngine`, `QueryOptions`, `BoundedQueryList<T>` | [phase-2.6-building-queries.md](phase-2.6-building-queries.md) |
| 2.7 | `BsmCheckpoint`, `BsmCheckpointSerializer`, `BsmCheckpointFileStore` | [phase-2.7-persistence.md](phase-2.7-persistence.md) |
| 2.8 | `BuildingStateService` full integration + `building_state_engine.hpp` | This document |
| 2.9.1 | `BuildingImporter`, `ImportValidator`, `ImportReport`, placeholders | [Import Pipeline](import-pipeline.md) ([2.9.1](phase-2.9.1-building-import.md)) |
| 2.9.2 | `EventBus`, `BoundedEventQueue`, backpressure, `ScopedSubscription` | [Event Bus](event-bus.md) ([2.9.2](phase-2.9.2-event-bus.md)) |
| 2.9.3 | `KDTree`, `QuadTree`, `Octree`, `GridIndex`, `SpatialCache`, auto-select | [Spatial Index](spatial-index.md) ([2.9.3](phase-2.9.3-spatial-acceleration.md)) |
| 2.9.4 | `TimeSyncMetadata`, `Simulation/Real/Replay/QnxClock`, `ClockSynchronizer` | [Delta & Time](delta-engine.md#5-first-class-time-synchronization-contract) ([2.9.4](phase-2.9.4-time-synchronization.md)) |
| 2.9.5 | `BuildingStateDelta`, `DeltaEncoder/Decoder/Validator/Merger` | [Delta Engine](delta-engine.md) ([2.9.5](phase-2.9.5-delta-engine.md)) |
| 2.9.6 | `OwnershipContract`, `kIsSingleOwnerNonCopyable`, lock hierarchy | [Thread Ownership](thread-ownership.md) ([2.9.6](phase-2.9.6-ownership-thread-safety.md)) |
| 2.9.7 | `PerformanceProfiler`, `ScopedProfile`, RSS/CPU/allocation hooks | [Performance Guide](../development/performance-guide.md) ([2.9.7](phase-2.9.7-performance-profiling.md)) |
| 2.9.8 | 100-floor / 50k-occupant / 2M-event mega-building stress suite | [Phase 2.9.8 Architecture](phase-2.9.8-stress-testing.md) |
| 2.9.9 | Production guides, updated diagrams, dependency graph, README | [Architecture Improvements](architecture-improvements.md) |

## 2. Build & Verification Commands

- **Host-only verification (non-QNX):** `./tools/verify-phase0.sh`
- **QNX SDP 8.0 target build (required target gate):**
  ```sh
  source <QNX_SDP_8_0>/qnxsdp-env.sh
  cmake --preset qnx-sdp8-aarch64
  cmake --build --preset qnx-sdp8-aarch64
  ```

## 3. Authority & Isolation Guarantees

- BSM is the current materialized view; MOC (`qnx/mission-core/`) retains exclusive mission lifecycle and dispatch authority.
- Synthetic/demo fixtures and DIS inputs carry explicit `ProvenanceKind::SyntheticDemo` / `EpistemicLabel::Simulated` tags and never masquerade as operational truth.
- `BsmCheckpointFileStore` accelerates recovery only and never replaces the append-only Emergency Black Box.
