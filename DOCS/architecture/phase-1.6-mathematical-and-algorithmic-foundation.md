# Phase 1.6 — Mathematical & Algorithmic Foundation

**Status:** Phase 1.6 Complete — **Architecture Frozen**  
**Next Phase:** Phase 2 (Building State Model implementation using these foundations)

## 1. Layer Diagram (Frozen Unidirectional Hierarchy)

```mermaid
flowchart TB
  App["Applications\n(qnx/*/src/main.cpp)"]
  Qnx["QNX Services\n(BuildingStateService, LoggerService, HealthMonitorService, ConfigurationService, IPCService)"]
  Shared["Shared Libraries\n(algorithms, state_machine, graph, spatial, serialization, validation, interfaces, events, diagnostics, errors, time, contracts, core, logger, config, ipc)"]
  Domain["Domain\n(shared/domain/ + shared/domain/ids/)"]
  Geom["Geometry\n(shared/geometry/)"]
  Units["Units\n(shared/units/)"]

  App --> Qnx
  Qnx --> Shared
  Shared --> Domain
  Domain --> Geom
  Geom --> Units
```

## 2. Dependency Diagram

```mermaid
flowchart LR
  Units["shared/units\n(13 Strong Quantities)"]
  Geom["shared/geometry\n(2D/3D Points, Vectors, Frames, Transforms)"]
  Domain["shared/domain\n(16 Entities, 14 Typed IDs)"]
  Graph["shared/graph\n(Directed/Undirected/Weighted Graph)"]
  Spatial["shared/spatial\n(SpatialIndex, Grid, KD/Quad/Octree APIs)"]
  SM["shared/state_machine\n(StateMachine, Transition, History)"]
  Ser["shared/serialization\n(Serializer, Deserializer, Versioned)"]
  Val["shared/validation\n(Validator, Rule, Report)"]
  Alg["shared/algorithms\n(routing, prediction, optimization, planning, localization, perception, graph, utilities)"]

  Units --> Geom
  Geom --> Spatial
  Domain --> Alg
  Geom --> Alg
  Graph --> Alg
  Units --> Alg
```

## 3. Layer Responsibilities

- **Mathematics (`shared/units/`, `shared/geometry/`):** Strong physical quantities (`Temperature`, `Distance`, `Speed`, `Velocity`, `Time`, `Mass`, `Area`, `Volume`, `SmokeDensity`, `GasConcentration`, `Visibility`, `Humidity`, `Pressure`) and immutable 2D/3D geometry and coordinate frames.
- **State Machine (`shared/state_machine/`):** Generic `StateMachine`, `Transition`, `TransitionGuard`, `TransitionAction`, `StateHistory`, `StateObserver`, `Lifecycle` interfaces without business states.
- **Graph (`shared/graph/`):** `DirectedGraph`, `UndirectedGraph`, `WeightedGraph`, `AdjacencyList`, `GraphBuilder`, and `GraphSerializer` without search or routing logic.
- **Spatial (`shared/spatial/`):** `SpatialIndex`, `GridIndex`, `KDTree`, `QuadTree`, `Octree`, `NearestNeighbor`, and `RegionQuery` interfaces.
- **Algorithms (`shared/algorithms/`):** Interface-only contracts across `routing/`, `prediction/`, `optimization/`, `planning/`, `localization/`, `perception/`, `graph/`, and `utilities/`.
- **Serialization (`shared/serialization/`):** `Serializer`, `Deserializer`, `BinarySerializer`, `JsonSerializer`, and `VersionedSerializer` interfaces with zero external libraries.
- **Validation (`shared/validation/`):** Generic `Validator`, `ValidationRule`, `ValidationContext`, `ValidationResult`, `ValidationReport`, and `ValidationException`.

## 4. Dependency Enforcement

`./tools/verify-phase0.sh` enforces bottom-up dependency isolation:
1. `shared/units/` cannot include any `firevision/*` headers.
2. `shared/geometry/` may only include `firevision/units/*` and `firevision/geometry/*`.
3. `shared/domain/` cannot include upper `qnx/`, `gateway/`, `frontend/`, `simulation/`, or `shared/*` infrastructure headers.
