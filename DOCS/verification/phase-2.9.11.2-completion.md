# Phase 2.9.11.2 Verification — Native Build Configurations

**Branch:** `phase-2.9.11.2/native-build-configurations`  
**Scope:** Added all `10` native Momentics build configurations inside `.cproject`, `.settings/language.settings.xml`, and `qnx/momentics/momentics-build.cmake` while keeping `CMakeLists.txt` and `CMakePresets.json` canonical and unmodified.

## 1. Configuration Matrix Verified

| Config Name in `.cproject` | Delegation Mode | Build Result | CTest Smoke Check |
|---|---|---|---|
| `QNX aarch64` | `qnx-sdp8-aarch64` preset | Open Gate (QNX SDK absent; fail-fast guard PASS) | Open Gate |
| `QNX x86_64` | `qnx-sdp8-x86_64` preset | Open Gate (QNX SDK absent; fail-fast guard PASS) | Open Gate |
| `Host` | `host-only-debug` preset | PASS (0 errors/warnings) | `4/4` PASS (`1.82s`) |
| `Debug` | `Debug` profile | PASS | `4/4` PASS (`1.73s`) |
| `Release` | `Release` profile | PASS | `4/4` PASS (`1.52s`) |
| `Profile` | `RelWithDebInfo` + `-fno-omit-frame-pointer` | PASS | `4/4` PASS (`1.47s`) |
| `Coverage` | `Debug` + `--coverage` | PASS | `4/4` PASS (`1.77s`) |
| `ASan` | `Debug` + `-fsanitize=address` | PASS | `4/4` PASS (`1.96s`) |
| `UBSan` | `Debug` + `-fsanitize=undefined` | PASS | `4/4` PASS (`2.21s`) |
| `TSan` | `Debug` + `-fsanitize=thread` | PASS | `4/4` PASS (`2.36s`) |

## 2. Full Verification Gate (`./tools/verify-phase0.sh`)

- All `29/29` CTest targets, Markdown relative links, XML parity checks across all `10` `.cproject` + `language.settings.xml` configurations, and fresh clone validation executed cleanly.
- QNX SDP 8.0 toolchain compilation remains open on macOS host (`QNX_HOST`/`QNX_TARGET` unavailable).
