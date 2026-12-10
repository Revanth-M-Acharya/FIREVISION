# Development Setup and Toolchain Guide

**Phase:** Phase 0 Foundation  
**Last Updated:** 2026-12-08

## 1. Target Platform: QNX SDP 8.0 and QNX Momentics

Per [08-qnx-service-architecture.md](../08-qnx-service-architecture.md), the Mission Orchestration Core (`qnx/services/`) targets **QNX SDP 8.0 (QNX Neutrino RTOS)** using native C++.

### Target Prerequisites (Required for Target Verification)

- **QNX Software Development Platform (SDP) 8.0** installed on a supported development host (Linux x86_64 / Windows / supported QNX host).
- Environment sourced via `source <QNX_SDP_8_0>/qnxsdp-env.sh`, exporting `QNX_HOST` and `QNX_TARGET`.
- **QNX Momentics IDE** (optional GUI; repository root includes portable `.project`, `.cproject`, `.settings/`, target profiles, and launch configs — see [Native QNX Momentics Integration](native-momentics-integration.md) and [QNX Momentics Import Guide](momentics-import-guide.md)).

### Target Configure and Build Commands

```sh
source /path/to/qnx800/qnxsdp-env.sh
cmake --preset qnx-sdp8-aarch64
cmake --build --preset qnx-sdp8-aarch64
```

For x86_64 QNX targets (e.g., QEMU/VM target):

```sh
cmake --preset qnx-sdp8-x86_64
cmake --build --preset qnx-sdp8-x86_64
```

> **Note:** `qnx/cmake/qnx-sdp8-toolchain.cmake` intentionally fails if `QNX_HOST` or `QNX_TARGET` is unset. Never fall back to a host compiler for a QNX target.

## 2. Host-Only C++ and Hygiene Tools

Host-only checks validate repository structure, Markdown links, CMake orchestration, and strict C++17 warning cleanliness. **Host-only builds do NOT prove QNX SDP 8.0 compatibility, ABI, or real-time timing.**

### Host Prerequisites

- `cmake` >= 3.23
- C++17 host compiler (`clang++` or `g++`)
- `python3` (for link and hygiene checks)
- Optional: `clang-format`, `clang-tidy`, Node.js/npm (for future `frontend/`), Python `uv`/pip (for future `gateway/`)

### Host-Only Build & Test Commands

```sh
cmake --preset host-only-debug
cmake --build --preset host-only-debug
ctest --preset host-only-debug --output-on-failure
```

### Full Phase 0 Local Verification Gate

```sh
./tools/verify-phase0.sh
```

## 3. Gateway (`gateway/`) and Web Client (`frontend/`) Setup (Phase 1+)

These layers are **non-safety-critical** and have only Phase 0 skeletons:

- **Gateway (`gateway/`):** Python + FastAPI. Pin all dependencies and commit lockfiles (`uv.lock` or pinned `requirements.lock`).
- **Web Client (`frontend/`):** React + Vite + TypeScript (`strict: true`). Install from committed `package-lock.json` (`npm ci`) and run `tsc --noEmit`, linter, tests, and `npm run build` before merge.

## 4. Dependency Selection and Supply-Chain Policy

1. Prefer C++ standard library and QNX SDP 8.0 platform APIs for `qnx/services/`.
2. Before adopting any external dependency, document: purpose, maintainer, exact pinned version, license, security/update process, transitive footprint, and QNX SDP 8.0 compatibility evidence (for core dependencies).
3. Avoid network fetches during ordinary CMake configure/build.
4. Keep `.env` files, private keys, tokens, and QNX license files out of version control.

## 5. Known Host-vs-Target Limitations

- macOS host (`AppleClang`) is **not** a QNX SDP 8.0 host and cannot run `qcc`/`q++` target builds or QNX Neutrino IPC/timing tests.
- Host-only CTest results (`phase0_foundation_test`) confirm only C++17 compilation and CMake preset wiring.
