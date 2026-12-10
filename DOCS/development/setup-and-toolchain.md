# Development Setup and Toolchain Guide

**Phase:** Phase 0 Foundation  
**Last Updated:** 2026-12-08

## 1. Target Platform: QNX SDP 8.0 and QNX Momentics

Per [08-qnx-service-architecture.md](../08-qnx-service-architecture.md), the Mission Orchestration Core (`qnx/services/`) targets **QNX SDP 8.0 (QNX Neutrino RTOS)** using native C++.

### Target Prerequisites (Required for Target Verification)

- **QNX Software Development Platform (SDP) 8.0** installed on a supported development host (Windows x86_64 / Linux x86_64).
- Environment initialized via `qnxsdp-env.bat` (Windows) or `source <QNX_SDP_8_0>/qnxsdp-env.sh` (Linux), exporting `QNX_HOST` and `QNX_TARGET`.
- **QNX Momentics IDE** (`qnx/momentics/open-momentics.bat` on Windows or `open-momentics.sh` on Linux; repository root includes portable `.project`, `.cproject`, `.settings/`, target profiles, and launch configs — see [Native QNX Momentics Integration](native-momentics-integration.md) and [QNX Momentics Import Guide](momentics-import-guide.md)).

### Target Configure, Build, and Install Commands

```sh
# Windows: call C:\qnx800\qnxsdp-env.bat
# Linux  : source /opt/qnx800/qnxsdp-env.sh
cmake --preset qnx-sdp8-x86_64
cmake --build --preset qnx-sdp8-x86_64 --parallel
cmake --build --preset qnx-sdp8-x86_64-install --parallel
```

For `aarch64le` QNX targets:

```sh
cmake --preset qnx-sdp8-aarch64
cmake --build --preset qnx-sdp8-aarch64 --parallel
cmake --build --preset qnx-sdp8-aarch64-install --parallel
```

> **Note:** `qnx/cmake/qnx-sdp8-toolchain.cmake` and `CMakeLists.txt` strictly reject Visual Studio, MSVC (`cl.exe`), and host compilers (`Host` / non-QNX fallback). `CMakePresets.json` selects `"Unix Makefiles"` with `${QNX_HOST}/usr/bin/make(.exe)` (`qcc`/`q++`) so CMake on Windows never falls back to Visual Studio generators.

## 2. Repository Hygiene & Verification Gate

Run the verification gate (`./tools/verify-phase0.sh` on POSIX/Git Bash) to check secret hygiene, Markdown relative links, dependency isolation, QNX preset/XML integrity, and live QNX builds when `QNX_HOST`/`QNX_TARGET` are active:

### Verification Prerequisites

- `cmake` >= 3.23 (`CMakePresets.json` v3+)
- QNX SDP 8.0 (`qcc`, `q++`, QNX `make`, `ntox86_64-*` / `ntoaarch64-*` binutils)
- `python3` (for link and hygiene checks)

### Full Verification Gate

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

## 5. Known Non-QNX Host Limitations

- Hosts without QNX SDP 8.0 (`QNX_HOST` / `QNX_TARGET` / `qcc` / `q++`) cannot compile native QNX binaries and intentionally fail fast during CMake configure.
