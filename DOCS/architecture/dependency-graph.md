# FireVision Dependency Graph & Layer Isolation

**Baseline:** Phase 2.9 Production-Ready Platform  
**Verification Script:** [verify-phase0.sh](../../tools/verify-phase0.sh)

## 1. Unidirectional Layer Architecture

Dependencies strictly flow downward (`Application -> Services -> Shared -> Domain -> Geometry -> Units`). No cycles or upward includes are allowed.

```mermaid
flowchart TB
  App["Application Binaries\n(qnx/*/src/main.cpp)"]
  Svc["QNX Services\n(BuildingStateService, LoggerService, HealthMonitorService,\nConfigurationService, IPCService)"]
  Infra["Shared Infrastructure\n(core, logger, config, ipc, interfaces, events,\ndiagnostics, errors, time, contracts, validation,\nserialization, state_machine, graph, spatial, algorithms)"]
  Dom["Canonical Domain\n(shared/domain + shared/domain/ids)"]
  Geom["Geometry\n(shared/geometry)"]
  Units["Units\n(shared/units)"]

  App --> Svc
  Svc --> Infra
  Infra --> Dom
  Dom --> Geom
  Geom --> Units
```

## 2. Updated CMake Target Dependency Graph (`shared/` + `qnx/building-state`)

Reflects exact `target_link_libraries` wiring verified across [CMakeLists.txt](../../CMakeLists.txt) and module build files:

```mermaid
flowchart LR
  Units["firevision_units"] --> Geom["firevision_geometry"]
  Geom --> Dom["firevision_domain"]
  Geom --> Spatial["firevision_spatial"]

  Time["firevision_time"] --> Diag["firevision_diagnostics"]
  Time --> Events["firevision_events"]
  Time --> Err["firevision_errors"]
  Dom --> Val["firevision_validation"]
  Dom --> Intf["firevision_interfaces"]
  Diag --> Intf
  Time --> Intf

  Core["firevision_core"] --> Cfg["firevision_config"]
  Core --> Log["firevision_logger"]
  Core --> Ipc["firevision_ipc"]
  Cfg --> Ipc
  Log --> Ipc

  Ipc --> BSM["firevision_building_state_lib"]
  Dom --> BSM
  Geom --> BSM
  Spatial --> BSM
  Graph["firevision_graph"] --> BSM
  Units --> BSM
  Val --> BSM
  Err --> BSM
  Diag --> BSM
  Events --> BSM
  SM["firevision_state_machine"] --> BSM
  Ser["firevision_serialization"] --> BSM
  Time --> BSM

  Core --> Sens["firevision_sensors"]
  Cfg --> Sens
  Log --> Sens
  Dom --> Sens
  Events --> Sens
  Intf --> Sens
  Val --> Sens
  Ser --> Sens
  Diag --> Sens

  BSM --> SvcBin["BuildingStateService"]
```

## 3. Enforced Isolation Rules

1. `shared/units/` has zero internal `firevision/*` dependencies.
2. `shared/geometry/` may only depend on `firevision/units/*` and `firevision/geometry/*`.
3. `shared/domain/` may only depend on `firevision/units/*`, `firevision/geometry/*`, and `firevision/domain/*` — never on `qnx/`, `shared/interfaces/`, `shared/events/`, `shared/ipc/`, or `shared/diagnostics/`.
4. Core QNX libraries and services (`shared/`, `qnx/`) never depend on `gateway/`, `frontend/`, or `simulation/`.
5. Checked automatically on every verification run by `./tools/verify-phase0.sh` (`[2b/5]`).
