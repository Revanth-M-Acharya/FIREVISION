# ADR-0001: Phase 0 Repository Structure, CMake Baseline, and Toolchain Isolation

- **Status:** Accepted
- **Date:** 2026-12-08
- **Author(s):** Phase 0 Architecture Setup
- **Governing Docs Impacted:** `DOCS/README.md`, `DOCS/01-project-constitution.md`, `DOCS/06-overall-system-architecture.md`, `DOCS/08-qnx-service-architecture.md`, `DOCS/17-development-roadmap.md`

## Context

Phase 0 requires establishing a clean, version-controlled repository (`FireVision`) with explicit ownership boundaries, reproducible build entry points, and strict separation between native QNX C++ core services, non-safety-critical gateway/web layers, and the isolated Digital Incident Simulator.

Additionally, the existing frozen design baseline resides in `DOCS/` (`01-project-constitution.md` through `17-development-roadmap.md`, plus `DOCS/README.md`).

## Decision

1. **Preserve `DOCS/` in place:** Keep all 18 existing frozen baseline documents under `DOCS/` untouched, and place Phase 0 ADRs, development guides, and verification records in `DOCS/decisions/`, `DOCS/development/`, and `DOCS/verification/` to avoid case-sensitivity conflicts between `DOCS/` and `docs/` on macOS vs. Linux.
2. **Explicit QNX vs. Host-Only CMake Gate:** Configure `CMakeLists.txt` to reject default host builds unless either `qnx/cmake/qnx-sdp8-toolchain.cmake` is used (`CMAKE_SYSTEM_NAME == QNX`) or `FIREVISION_ALLOW_HOST_TOOLS_ONLY=ON` (via `host-only-debug` preset) is explicitly selected.
3. **C++17 Baseline (Provisional Pending QNX SDP 8.0 Confirmation):** Set `CMAKE_CXX_STANDARD 17` with strict warnings (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`) on owned targets, to be verified against the pinned QNX SDP 8.0 `q++` toolchain once available.
4. **Minimal Phase 0 Target:** Provide only `firevision_phase0_metadata` and `tests/unit/phase0_foundation_test.cpp` to validate CMake orchestration without implementing operational product behavior.

## Alternatives Considered

- **Renaming `DOCS/` to `docs/`:** Rejected to preserve existing user layout and avoid unnecessary churn on frozen baseline paths.
- **Allowing plain `cmake` to build with the host compiler by default:** Rejected because silent host fallback risks masking QNX target incompatibilities.

## Consequences

- Developers and CI can validate repository hygiene, link integrity, and C++17 strict-warning compilation on host machines while keeping host-only results clearly separated from QNX target verification.
- QNX SDP 8.0 target compilation (`qnx-sdp8-aarch64` / `qnx-sdp8-x86_64`) remains an explicit Phase 1 entry prerequisite until run on an environment with QNX SDP 8.0 installed.
