# QNX Momentics IDE Guidance (`qnx/momentics/`)

This directory holds reproducible workspace setup guidance for **QNX Momentics IDE** (QNX SDP 8.0).

> **Repository Hygiene Rule:** Never commit local Eclipse/Momentics machine state (`.metadata/`, `.project`, `.cproject`, `*.launch`). Those paths are excluded in `.gitignore`.

## Recommended Momentics Setup (Phase 1+)

1. Source QNX SDP 8.0 environment (`source <QNX_SDP_8_0>/qnxsdp-env.sh`) before launching Momentics.
2. Import FireVision as an existing CMake project pointing to the repository root `CMakeLists.txt`.
3. Select the `qnx-sdp8-aarch64` or `qnx-sdp8-x86_64` preset from `CMakePresets.json` so Momentics uses `qnx/cmake/qnx-sdp8-toolchain.cmake`.
4. Configure out-of-source build directories under `build/` (already ignored by `.gitignore`).
5. Run target binaries and timing/resource profiling on a QNX SDP 8.0 target image or VM, and record evidence under `DOCS/verification/`.
