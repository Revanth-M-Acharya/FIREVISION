# Phase 1.5 — Architecture Hardening

**Status:** Phase 1.5 Complete (Architecture Only — No New Features or Operational Logic)  
**Purpose:** Strengthen scalability, type safety, and dependency boundaries before Phase 2.

## 1. Layer Diagram (Strict Unidirectional Dependencies)

```mermaid
flowchart TB
  App["Application Layer\n(qnx/*/src/main.cpp)"]
  Services["Services Layer\n(BuildingStateService, LoggerService, HealthMonitorService, ConfigurationService, IPCService)"]
  Shared["Shared Infrastructure Layer\n(shared/core, shared/logger, shared/config, shared/ipc,\nshared/interfaces, shared/events, shared/diagnostics,\nshared/errors, shared/time, shared/contracts)"]
  Domain["Canonical Domain Layer\n(shared/domain/ + shared/domain/ids/)"]

  App --> Services
  Services --> Shared
  Shared --> Domain
```

## 2. Dependency Graph

```mermaid
flowchart LR
  Domain["shared/domain\n(Entities & Typed IDs)"]
  Time["shared/time\n(Timestamp, Duration, Clock)"]
  Errors["shared/errors\n(FireVisionException, ErrorContext)"]
  Diag["shared/diagnostics\n(DiagnosticProvider, HealthSnapshot)"]
  Events["shared/events\n(Event, EventDispatcher API)"]
  Contracts["shared/contracts\n(ContractVersion, ServiceContracts)"]
  Interfaces["shared/interfaces\n(IService, ILogger, IBuildingStateService, ...)"]
  Core["shared/core\n(Status, Result, ServiceLifecycle)"]
  Cfg["shared/config"]
  Log["shared/logger"]
  Ipc["shared/ipc"]
  QnxSvc["qnx/* Services"]

  Time --> Errors
  Time --> Diag
  Time --> Events
  Domain --> Interfaces
  Diag --> Interfaces
  Time --> Interfaces
  Core --> Cfg
  Core --> Log
  Core --> Ipc
  Cfg --> Ipc
  Log --> Ipc
  Ipc --> QnxSvc
  Interfaces --> QnxSvc
  Contracts --> QnxSvc
```

## 3. Enforced Dependency Rules

1. **Unidirectional flow only:** `Application -> Services -> Shared -> Domain`. Never reverse.
2. **Domain isolation:** `shared/domain/` must never `#include` or depend on `qnx/`, `gateway/`, `frontend/`, `simulation/`, `shared/interfaces/`, `shared/events/`, `shared/ipc/`, or `shared/diagnostics/`.
3. **UI / Gateway / Simulation isolation:** No core service or shared domain/infrastructure layer may depend on `frontend/`, `gateway/`, or `simulation/`.
4. **Automated enforcement:** `./tools/verify-phase0.sh` checks `shared/domain/` headers on every run to guarantee zero forbidden includes.
