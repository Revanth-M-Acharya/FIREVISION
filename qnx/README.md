# QNX Native Core (`qnx/`)

**Owner:** Core/QNX Workstream  
**Target Platform:** QNX SDP 8.0 (QNX Neutrino RTOS)  
**Language:** Native C++ (C++17 baseline)  
**Phase Status:** Phase 0 foundation only (no operational services implemented)

## Boundary and Authority

All safety-critical and deterministic mission orchestration services live under `qnx/services/` and compile natively for QNX SDP 8.0 using [qnx/cmake/qnx-sdp8-toolchain.cmake](cmake/qnx-sdp8-toolchain.cmake) or QNX Momentics.

- **No silent host fallback:** Host builds are strictly for Phase 0/unit syntax checks and never satisfy QNX target build or timing gates.
- **No browser-facing endpoints:** Core QNX services communicate through bounded, versioned, authenticated IPC contracts (`DOCS/08-qnx-service-architecture.md`).
- **Human command authority:** The MOC owns mission lifecycle state and policy checks, but operational dispatch requires explicit authorized human approval.
