# FireVision

**Emergency Mission Orchestration Platform (EMOP)**  
**Current Stage:** Phase 2.9 — Building State Engine Production Readiness & Architecture Hardening (Non-Operational)  
**Target Core Platform:** QNX SDP 8.0 / QNX Neutrino RTOS (Native C++)

> **Non-Operational Notice:** FireVision is preparing the deterministic Building State Engine and infrastructure baseline prior to Phase 3 (Sensor Fusion & AI Perception). Operational deployment requires full release-gate completion, hazard analysis, target QNX timing/resource verification, and jurisdictional approval per [01-project-constitution.md](DOCS/01-project-constitution.md).

## Purpose and Authority Model

FireVision helps authorized incident command teams maintain a shared, current understanding of a building incident and coordinate explainable response missions.

- **Human command authority:** FireVision recommends and records; a designated human commander retains authority to approve, modify, hold, cancel, or override operational missions.
- **Mission Orchestration Core (MOC):** Native C++ QNX services own mission lifecycle state, policy checks, and coordination state.
- **Building State Model (BSM) & Black Box:** BSM is the versioned current materialized view (`qnx/building-state/`) supporting Full and Delta snapshots, synchronized time contracts, and spatial acceleration; the append-only Black Box is the durable audit and replay source.
- **Digital Incident Simulator (DIS):** External synthetic event source limited strictly to development, validation, and clearly labeled demonstration (`ProvenanceKind::SyntheticDemo`). It is never a production dependency or route to operational dispatch.

## Hardened Runtime Architecture (Phase 2.9)

```mermaid
flowchart TB
  Json["building.json (1.0.0)"] --> Imp["BuildingImporter & ImportValidator"]
  Imp --> SDM["StaticBuildingDigitalModel"]
  SDM --> WSM["WorldStateManager (Single Owner under mutex_)"]

  Clk["Simulation / Real / Replay / QNX Clocks"] --> Sync["ClockSynchronizer & TimeSyncMetadata"]
  Sync --> WSM

  WSM --> Delta["DeltaEncoder / Decoder / Merger\n(Full & Delta Snapshots)"]
  WSM -->|"Non-blocking enqueue"| Bus["EventBus (shared/events)\nPriority Queue + Backpressure"]
  WSM --> Snap["WorldStateSnapshot"]
  Snap --> Query["BuildingQueryEngine\n(KDTree / QuadTree / Octree / Grid + SpatialCache)"]
```

## Controlling Documents & Production Guides

The frozen 17-document design baseline lives in [`DOCS/`](DOCS/README.md):

- [Master Design Reference](DOCS/README.md)
- [01 — Project Constitution](DOCS/01-project-constitution.md)
- [02 — Vision & Product Specification](DOCS/02-vision-product-specification.md)
- [06 — Overall System Architecture](DOCS/06-overall-system-architecture.md)
- [08 — QNX Service Architecture](DOCS/08-qnx-service-architecture.md)
- [17 — Development Roadmap](DOCS/17-development-roadmap.md)

**Phase 2.9 Architecture & Engineering Guides:**

- [Phase 2.9 Architecture Improvements Overview](DOCS/architecture/architecture-improvements.md)
- [Commander Tablet Console Architecture (Phases 12.1 – 12.10)](docs/architecture/commander-tablet-architecture.md)
- [Dependency Graph & Layer Isolation](DOCS/architecture/dependency-graph.md)
- [Building Import Pipeline](DOCS/architecture/import-pipeline.md)
- [Event Bus & Backpressure](DOCS/architecture/event-bus.md)
- [Spatial Index & Query Acceleration](DOCS/architecture/spatial-index.md)
- [Thread Ownership & Lock Hierarchy](DOCS/architecture/thread-ownership.md)
- [Delta Engine & Synchronized Time](DOCS/architecture/delta-engine.md)
- [Performance & Capacity Guide](DOCS/development/performance-guide.md)
- [C++ Developer Guide](DOCS/development/developer-guide.md)
- [Native QNX Momentics Integration Guide](DOCS/development/native-momentics-integration.md)
- [QNX Momentics IDE Import Guide](DOCS/development/momentics-import-guide.md)
- [Development Setup & Toolchain Guide](DOCS/development/setup-and-toolchain.md)

## Repository Layout

```text
FireVision/
├── README.md
├── CONTRIBUTING.md
├── SECURITY.md
├── CMakeLists.txt              # Top-level QNX SDP 8.0 native C++17 build orchestration
├── CMakePresets.json           # QNX SDP 8.0 CMake configure, build & install presets (Unix Makefiles)
├── DOCS/                       # Frozen 17-doc baseline, Phase 1-2.9 guides, verification records
├── qnx/
│   ├── cmake/                  # QNX SDP 8.0 toolchain file (no silent host fallback)
│   ├── momentics/              # QNX Momentics IDE launches, target profiles, CMake bridge, workspace prefs
│   ├── building-state/         # Building State Engine: Import, WorldStateManager, DeltaEngine, Spatial Queries, Persistence
│   ├── logger/                 # LoggerService (native QNX C++)
│   ├── watchdog/               # HealthMonitorService (native QNX C++)
│   ├── config-service/         # ConfigurationService (native QNX C++)
│   └── ipc-service/            # IPCService (native QNX C++)
├── shared/
│   ├── units/                  # Strong physical units (innermost layer)
│   ├── geometry/               # Immutable 2D/3D math, transforms, coordinate frames
│   ├── domain/                 # Canonical domain entities & strongly typed IDs
│   ├── state_machine/          # Generic state machine interfaces
│   ├── graph/                  # Directed/undirected/weighted graph structures
│   ├── spatial/                # KDTree, QuadTree, Octree, GridIndex, SpatialCache, AdaptiveSpatialIndex
│   ├── serialization/          # Binary/JSON/versioned serializer contracts
│   ├── validation/             # Validation rule & report framework
│   ├── algorithms/             # Deterministic algorithm interfaces
│   ├── interfaces/             # Pure abstract service & infrastructure interfaces
│   ├── events/                 # Production EventBus, priority BoundedEventQueue, ScopedSubscription
│   ├── diagnostics/            # PerformanceProfiler, ScopedProfile, health & metrics models
│   ├── errors/                 # Structured FireVisionException & ErrorContext
│   ├── time/                   # SimulationClock, RealClock, ReplayClock, QnxClock, ClockSynchronizer, TimeSyncMetadata
│   ├── contracts/              # Versioned schemas, ContractVersion & compatibility rules
│   ├── core/                   # Status, Result, ServiceLifecycle, OwnershipContract catalog
│   ├── logger/                 # Structured thread-safe logger
│   ├── config/                 # ConfigLoader & ConfigSchema validation
│   └── ipc/                    # QNX Neutrino native IPC & Ping/Status/Heartbeat
├── gateway/                    # Non-safety-critical FastAPI visualization bridge
├── frontend/                   # Non-safety-critical React/TS/Vite Command Center UI
├── simulation/                 # Isolated Digital Incident Simulator (validation/demo only)
├── assets/                     # Static diagrams & non-sensitive floorplan templates
├── tests/                      # 29 unit, integration, contract & stress test executables
├── tools/                      # Reproducible verification scripts
└── deploy/                     # Deployment and environment templates (no secrets)
```

## Prerequisites

- **QNX SDP 8.0 (mandatory):** `QNX_HOST`, `QNX_TARGET`, `qcc`, `q++`, QNX `make`, and QNX Momentics IDE (Windows / Linux).
- **Build & verification tools:** CMake >= 3.23 and Python 3 (`verify-phase0.sh`).

## Quick Verification

Run the repository verification gate (hygiene, Markdown links, dependency isolation, strict QNX preset validation, and QNX build when `QNX_HOST`/`QNX_TARGET` are active):

```sh
./tools/verify-phase0.sh
```

To configure, build, and install natively for **QNX SDP 8.0** (after `qnxsdp-env.bat` on Windows or `source <QNX_SDP_8_0>/qnxsdp-env.sh` on Linux):

```sh
cmake --preset qnx-sdp8-x86_64
cmake --build --preset qnx-sdp8-x86_64 --parallel
cmake --build --preset qnx-sdp8-x86_64-install --parallel
```

Or for QNX `aarch64le`:

```sh
cmake --preset qnx-sdp8-aarch64
cmake --build --preset qnx-sdp8-aarch64 --parallel
cmake --build --preset qnx-sdp8-aarch64-install --parallel
```

See [Development Setup & Toolchain Guide](DOCS/development/setup-and-toolchain.md) and [QNX Momentics IDE Import Guide](DOCS/development/momentics-import-guide.md) for Windows & Linux Momentics setup details.
