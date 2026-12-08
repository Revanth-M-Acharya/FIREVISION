# FireVision

**Emergency Mission Orchestration Platform (EMOP)**  
**Phase:** Phase 0 — Project Foundation (Non-Operational)  
**Target Core Platform:** QNX SDP 8.0 / QNX Neutrino RTOS (Native C++)

> **Non-Operational Notice:** FireVision is currently in **Phase 0 (Project Foundation)**. It contains no operational mission orchestration, sensor fusion, or dispatch functionality. Any prototype, hackathon, or simulated behavior in later phases is non-operational; operational deployment requires full release-gate completion, hazard analysis, target QNX timing/resource verification, and jurisdictional approval per [01-project-constitution.md](DOCS/01-project-constitution.md).

## Purpose and Authority Model

FireVision helps authorized incident command teams maintain a shared, current understanding of a building incident and coordinate explainable response missions.

- **Human command authority:** FireVision recommends and records; a designated human commander retains authority to approve, modify, hold, cancel, or override operational missions.
- **Mission Orchestration Core (MOC):** Native C++ QNX services own mission lifecycle state, policy checks, and coordination state.
- **Building State Model (BSM) & Black Box:** BSM is the versioned current materialized view; the append-only Black Box is the durable audit and replay source.
- **Digital Incident Simulator (DIS):** External synthetic event source limited strictly to development, validation, and clearly labeled demonstration. It is never a production dependency or route to operational dispatch.

## Controlling Documents

The frozen design baseline lives in [`DOCS/`](DOCS/README.md):

- [Master Design Reference](DOCS/README.md)
- [01 — Project Constitution](DOCS/01-project-constitution.md)
- [02 — Vision & Product Specification](DOCS/02-vision-product-specification.md)
- [06 — Overall System Architecture](DOCS/06-overall-system-architecture.md)
- [08 — QNX Service Architecture](DOCS/08-qnx-service-architecture.md)
- [17 — Development Roadmap](DOCS/17-development-roadmap.md)

Phase 0 foundation documents:

- [Development Setup & Toolchain Guide](DOCS/development/setup-and-toolchain.md)
- [Architecture Decision Records (ADRs)](DOCS/decisions/0001-phase0-repository-and-build-baseline.md)
- [Phase 0 Completion Record](DOCS/verification/phase-0-completion.md)

## Repository Layout

```text
FireVision/
├── README.md
├── CONTRIBUTING.md
├── SECURITY.md
├── CMakeLists.txt              # Top-level native C++ build orchestration
├── CMakePresets.json           # Explicit QNX vs. host-only CMake presets
├── .gitignore
├── .editorconfig
├── .clang-format
├── .clang-tidy
├── .github/
│   ├── workflows/              # Supported CI hygiene & host-only build checks
│   ├── ISSUE_TEMPLATE/
│   └── pull_request_template.md
├── DOCS/                       # Frozen 17-doc baseline + ADRs, dev guides, verification
├── qnx/
│   ├── cmake/                  # QNX SDP 8.0 toolchain file (no silent host fallback)
│   ├── momentics/              # QNX Momentics workspace guidance (no machine state)
│   ├── services/               # Service architecture overview
│   ├── mission-core/           # MOC lifecycle & policy (native QNX C++)
│   ├── building-state/         # Building State Model (native QNX C++)
│   ├── mission-graph/          # Dynamic Mission Graph (native QNX C++)
│   ├── risk-engine/            # Hazard & risk assessment (native QNX C++)
│   ├── route-planner/          # Deterministic route feasibility (native QNX C++)
│   ├── scheduler/              # Bounded task/resource scheduler (native QNX C++)
│   ├── logger/                 # Emergency Black Box client (native QNX C++)
│   ├── watchdog/               # Supervision & health monitoring (native QNX C++)
│   └── gateway/                # QNX-side bounded IPC bridge
├── shared/
│   ├── units/                  # Strong physical units (innermost layer)
│   ├── geometry/               # Immutable 2D/3D math, transforms, coordinate frames
│   ├── domain/                 # Canonical domain entities & strongly typed IDs
│   ├── state_machine/          # Generic state machine interfaces
│   ├── graph/                  # Generic directed/undirected/weighted graph structures
│   ├── spatial/                # Spatial index interfaces (Grid, KDTree, QuadTree, Octree)
│   ├── serialization/          # Binary/JSON/versioned serializer interfaces
│   ├── validation/             # Generic rule/report validation framework
│   ├── algorithms/             # Algorithm interfaces (routing, prediction, planning, etc.)
│   ├── interfaces/             # Pure abstract service & infrastructure interfaces
│   ├── events/                 # Internal event Publish/Subscribe/Dispatch interfaces
│   ├── diagnostics/            # Service status, health snapshot, version & metrics models
│   ├── errors/                 # Structured FireVisionException & ErrorContext
│   ├── time/                   # Clock, SteadyClock, SystemClock, Timestamp, Duration
│   ├── contracts/              # Versioned schemas, ContractVersion & compatibility rules
│   ├── core/                   # Status, Result, ServiceLifecycle
│   ├── logger/                 # Structured thread-safe logger
│   ├── config/                 # ConfigLoader & ConfigSchema validation
│   ├── ipc/                    # QNX Neutrino native IPC & Ping/Status/Heartbeat
│   ├── models/                 # Canonical data model docs
│   ├── algorithms/             # Deterministic algorithm docs
│   ├── protocol/               # IPC & wire protocol specs
│   ├── constants/              # Shared bounds & enums
│   └── utilities/              # Portable C++17/POSIX utilities
├── gateway/                    # Non-safety-critical FastAPI visualization bridge
├── frontend/                   # Non-safety-critical React/TS/Vite Command Center UI
├── simulation/                 # Isolated Digital Incident Simulator (validation/demo only)
├── assets/                     # Static diagrams & non-sensitive floorplan templates
├── tests/                      # Unit, integration, contract tests, and fixtures
├── tools/                      # Reproducible verification scripts
└── deploy/                     # Deployment and environment templates (no secrets)
```

## Prerequisites

- **Target QNX builds (required for target verification):** QNX SDP 8.0 (`QNX_HOST`, `QNX_TARGET`, `qcc`/`q++`), QNX Momentics IDE (optional GUI).
- **Host-only Phase 0 checks (non-target):**
  - CMake >= 3.23
  - Host C++17 compiler (Clang or GCC)
  - Python 3 (for repository hygiene/link verification)
  - Optional: `clang-format`, `clang-tidy`, Node.js/npm (for future `frontend/`), Python `uv`/pip (for future `gateway/`)

## Quick Verification (Phase 0)

Run the single documented local verification script from the repository root:

```sh
./tools/verify-phase0.sh
```

To run the **host-only** CMake configure, build, and test cycle explicitly (this does **not** prove QNX SDP 8.0 compatibility):

```sh
cmake --preset host-only-debug
cmake --build --preset host-only-debug
ctest --preset host-only-debug --output-on-failure
```

To configure for **QNX SDP 8.0** (requires sourced `qnxsdp-env.sh`):

```sh
cmake --preset qnx-sdp8-aarch64
cmake --build --preset qnx-sdp8-aarch64
```

See [Development Setup & Toolchain Guide](DOCS/development/setup-and-toolchain.md) for full details and known host-vs-target limitations.
