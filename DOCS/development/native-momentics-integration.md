# FireVision Native QNX Momentics IDE Integration Guide

**Target Platform:** QNX SDP 8.0 / QNX Neutrino RTOS (`aarch64le` & `x86_64`)  
**Canonical Build System:** Root [CMakeLists.txt](../../CMakeLists.txt) + [CMakePresets.json](../../CMakePresets.json) + [qnx-sdp8-toolchain.cmake](../../qnx/cmake/qnx-sdp8-toolchain.cmake)  
**IDE Metadata:** [`.project`](../../.project), [`.cproject`](../../.cproject), [`.settings/`](../../.settings/org.eclipse.cdt.core.prefs), [`qnx/momentics/`](../../qnx/momentics/README.md)

---

## 1. Architecture

FireVision preserves CMake as the single source of truth while exposing first-class Eclipse CDT / QNX Development Environment (`com.qnx.tools.ide.qde.core.qnxnature`) integration:

```mermaid
flowchart TB
  IDE["QNX Momentics IDE (qde)\nFile -> Import -> Existing Project"] --> Meta[".project + .cproject + .settings/\n(10 Configurations, Natures, Indexer, Build Vars)"]
  Meta --> Bridge["qnx/momentics/momentics-build.cmake\n(Cross-platform cmake -P preset bridge)"]
  Bridge --> CMake["Canonical CMakeLists.txt + CMakePresets.json\n+ qnx/cmake/qnx-sdp8-toolchain.cmake"]
  CMake --> Artifacts["Out-of-source Build Artifacts\n(build/<preset>/qnx/* & tests/*)"]

  Artifacts --> Launch["qnx/momentics/launches/ (34 configs)\n(Services, Groups, Attach, Profile, Restart, Wizards, Deploy)"]
  Launch --> Target["QNX Target Navigator (qconn :8000)\n+ Deploy Pipeline -> /tmp/firevision"]
  Launch --> GDB["DSF-GDB (nto*-gdb + qnx-gdbinit\n+ firevision_printers.py)"]
```

Core rules enforced by this integration:
- **Zero duplicated build logic:** `.cproject` never redefines compiler flags or source file lists; `momentics-build.cmake` calls `cmake --preset` and `cmake --build --preset`.
- **Zero hardcoded machine paths:** All project, include, GDB, launch, and deployment paths use `${workspace_loc:/FireVision}`, `${env_var:QNX_HOST}`, `${env_var:QNX_TARGET}`, and `${env_var:QNX_TARGET_HOST}`.
- **Clean git working tree:** Local runtime `.metadata/` stays ignored by `.gitignore`; portable project metadata, shared `.launch` files, target templates, and workspace templates are versioned cleanly.

---

## 2. Workspace Layout

```text
PROJECT_FIRE/
├── .project                             # FireVision C/C++ + Managed Make + Scanner + QNX QDE natures
├── .cproject                            # 10 native Momentics configurations + CDT macros & includes
├── .settings/
│   ├── language.settings.xml            # qcc/q++/clang++/g++ build output parser & specs detector
│   ├── org.eclipse.cdt.core.prefs       # Fast indexer, 4-space K&R formatter, safety task tags
│   ├── org.eclipse.cdt.ui.prefs         # _FireVision_Cpp17 formatter profile & code template flags
│   ├── org.eclipse.core.resources.prefs # UTF-8 workspace project encoding
│   ├── org.eclipse.core.runtime.prefs   # LF (\n) line endings
│   └── org.eclipse.team.core.prefs      # Derived-artifact Team ignores (build/, .metadata/, etc.)
└── qnx/momentics/
    ├── momentics-build.cmake            # Canonical CMake preset/profile delegation script
    ├── open-momentics.sh                # Sources check + auto-workspace bootstrap + qde launch
    ├── verify-fresh-clone.sh            # Zero-manual-steps end-to-end fresh-clone verification
    ├── workspace/                       # .epf prefs, working-sets.xml, formatter, templates, scopes
    ├── targets/                         # qnx-sdp8-targets.xml, Target Navigator .epf, qconn check
    ├── debug/                           # qnx-gdbinit, firevision_printers.py, auto-attach.sh
    ├── launches/                        # 34 .launch configs + manage-service.sh lifecycle gate
    ├── wizards/                         # firevision_wizard.py (service/ipc/module/test/library)
    └── deploy/                          # 7-stage deploy.sh (local, qemu, hardware, network)
```

---

## 3. Import Guide (Zero Manual Configuration)

### Quick GUI Import
1. Source QNX SDP 8.0 (`source <QNX_SDP_8_0>/qnxsdp-env.sh`) before launching Momentics.
2. Open **QNX Momentics IDE** (`qde`) choosing any external workspace directory outside `PROJECT_FIRE`.
3. Select **File -> Import... -> General -> Existing Projects into Workspace -> Next**.
4. Browse to cloned `PROJECT_FIRE`, verify `FireVision` is checked (leave **Copy projects into workspace** unchecked), and click **Finish**.

> **[Screenshot Placeholder — Existing Projects Import Dialog]:** Shows `PROJECT_FIRE` resolved as project `FireVision` with `.project` and `.cproject` detected automatically.

### Automated Workspace Launch (Includes Working Sets & Search Scopes)
```sh
source /path/to/qnx800/qnxsdp-env.sh
./qnx/momentics/open-momentics.sh
```
`open-momentics.sh` invokes `qnx/momentics/workspace/bootstrap-workspace.sh` first on a fresh workspace so Working Sets (`FireVision_Shared_Core`, `FireVision_QNX_Services`, `FireVision_Tests_Tools`, `FireVision_Momentics_Docs`), Target Navigator `qconn` defaults, formatter rules, code templates, and Team ignores populate without extra dialogs.

---

## 4. Build Guide

Open **Project -> Build Configurations -> Set Active** (or **Project Properties -> C/C++ Build**):

| Configuration | CMake Preset / Flags | Output Directory | Intended Use |
|---|---|---|---|
| `QNX aarch64` *(default)* | `qnx-sdp8-aarch64` preset | `build/qnx-sdp8-aarch64/` | Production QNX ARM64 hardware / QEMU |
| `QNX x86_64` | `qnx-sdp8-x86_64` preset | `build/qnx-sdp8-x86_64/` | QNX x86_64 QEMU / VM targets |
| `Host` | `host-only-debug` preset | `build/host-only-debug/` | Host non-QNX CI & CTest checks |
| `Debug` | `CMAKE_BUILD_TYPE=Debug` | `build/momentics-debug/` | Unoptimized debugging (`-O0 -g`) |
| `Release` | `CMAKE_BUILD_TYPE=Release` | `build/momentics-release/` | Optimized (`-O3 / NDEBUG=1`) benchmarks |
| `Profile` | `RelWithDebInfo` + `-fno-omit-frame-pointer` | `build/momentics-profile/` | QNX System Profiler / sampling |
| `Coverage` | `Debug` + `--coverage` | `build/momentics-coverage/` | Statement/branch coverage (`gcov`/`llvm-cov`) |
| `ASan` | `Debug` + `-fsanitize=address` | `build/momentics-asan/` | Heap/stack/use-after-free detection |
| `UBSan` | `Debug` + `-fsanitize=undefined` | `build/momentics-ubsan/` | Undefined behavior detection |
| `TSan` | `Debug` + `-fsanitize=thread` | `build/momentics-tsan/` | Data race & lock inversion detection |

Press **Ctrl+B** (`Project -> Build Project`) to auto-configure (on first build) and build in parallel. **Project -> Clean** cleans the active CMake directory.

> **[Screenshot Placeholder — C/C++ Build Configuration Selector]:** Displays all `10` FireVision build configurations cleanly inside **Project Properties -> C/C++ Build**.

---

## 5. Debug Guide

All QNX service launches configure Eclipse CDT DSF-GDB automatically:
- **GDB Driver:** `${env_var:QNX_HOST}/usr/bin/ntoaarch64-gdb` (or `ntox86_64-gdb`).
- **Init Script:** [`qnx-gdbinit`](../../qnx/momentics/debug/qnx-gdbinit) configures:
  - Breakpoints (`DEBUGGER_STOP_AT_MAIN=true`, `set breakpoint pending on`, `defaultProject` source locator)
  - Shared libraries (`AUTO_SOLIB=true`, `SOLIB_PATH` pointing to `$QNX_TARGET/*/lib` & service build dirs)
  - FireVision Python pretty-printers ([`firevision_printers.py`](../../qnx/momentics/debug/firevision_printers.py)) for `TypedId<Tag>`, `Duration`, `Timestamp`, `Point3D`, `Vector3D`, and `Status`
  - Thread inspection (`set print thread-events on`, `set scheduler-locking off`, 128-frame backtraces)
  - Multi-process tracking (`set detach-on-fork off`, `set follow-fork-mode child`)
  - Neutrino signal handling (`SIGPIPE` pass/nostop, `SIGUSR1`/`SIGUSR2` print/nostop, `SIGTERM` stop to inspect shutdown, fatal signals stop/nopass)
- **Live Debugging & Remote Attach:**
  - Single service debug: **Debug Configurations -> C/C++ QNX Application -> `BuildingStateService_qnx_aarch64`**
  - Dependency-ordered debug: **`Group_Debug_Service_qnx_aarch64`** (runs `Logger` -> `Config` -> `IPC`, then debugs `BuildingStateService`)
  - Attach to running daemon: **`*_Attach.launch`** (`com.qnx.tools.ide.qde.launch.qnxAttach`) or `./qnx/momentics/debug/auto-attach.sh <Service> [aarch64|x86_64] [pid]`

> **[Screenshot Placeholder — Debug Perspective & Pretty Printers]:** Shows `BuildingStateService` halted inside `main()`, active threads view, source lookup resolving `qnx/building-state/src/`, and formatted `BuildingId` / `Status` variables.

---

## 6. Deployment Guide

One-click 7-stage deployment pipeline ([`deploy.sh`](../../qnx/momentics/deploy/deploy.sh)):
`Build -> Upload -> Deploy -> Launch -> Attach Debugger -> Collect Logs -> Return Status`

- **Local Smoke Deploy:** `Deploy_Local_Smoke.launch` (`./qnx/momentics/deploy/deploy.sh --mode local --verify-smoke`)
- **QEMU Deploy:** `Deploy_QEMU_QNX.launch` (`--mode qemu`)
- **Remote Hardware Deploy:** `Deploy_Remote_Hardware_QNX.launch` (`--mode hardware` using `$QNX_TARGET_HOST` / `$QNX_SSH_TARGET`)
- **Network Subnet Deploy:** `Deploy_Network_QNX.launch` (`--mode network`, supports `--attach <Service>`)

Target profiles live in [`qnx-sdp8-targets.xml`](../../qnx/momentics/targets/qnx-sdp8-targets.xml) and automatically deploy executables + `config/development.conf` into `/tmp/firevision`.

---

## 7. Scaffolding Wizards

Create new components directly from **Run -> External Tools / Launch Configurations** (`Wizard_New_*.launch`) or CLI via [`firevision_wizard.py`](../../qnx/momentics/wizards/firevision_wizard.py):
- `service <name>`, `ipc <name>`, `module <name>`, `test <name>`, `library <name>`

Every wizard creates FireVision-compliant headers/sources, updates `CMakeLists.txt`, registers `.cproject` include paths, emits `.launch` configs (for services), and generates module documentation automatically.

---

## 8. Troubleshooting, Common Errors & FAQ

### Common Errors & Resolutions

| Symptom | Cause | Resolution |
|---|---|---|
| `QNX_HOST is not set. Source QNX SDP 8.0 qnxsdp-env.sh...` | Momentics launched without sourcing SDP 8.0 env. | Close `qde`, run `source <QNX_SDP_8_0>/qnxsdp-env.sh`, launch via `./qnx/momentics/open-momentics.sh`. |
| Indexer shows unresolved QNX headers (`<sys/neutrino.h>`) | Active config missing `QNX_TARGET` in launching shell or project not rebuilt after import. | Source `qnxsdp-env.sh`, verify `$QNX_TARGET/usr/include` exists, then right-click project -> **Index -> Rebuild**. |
| Launch group aborts at Step 0 (`FAILURE_DETECTED`) | Service binaries not built yet for the selected preset. | Press **Ctrl+B** first (`QNX aarch64`) before triggering `All_QNX_Services_qnx_aarch64`. |
| Target launch fails connecting to `qconn` | `qconn` not running on target or `$QNX_TARGET_HOST` unset. | Run `./qnx/momentics/targets/check-qconn-target.sh <ip> 8000` and start `qconn` on target. |

### FAQ

1. **Does Momentics overwrite CMakeLists.txt?**  
   No. `managedBuildOn="false"` ensures Momentics never generates Makefiles over the repo; every build executes canonical CMake via `momentics-build.cmake`.
2. **Are `.metadata/` workspace files committed?**  
   No. `.metadata/` stays ignored by `.gitignore`. Only portable project config (`.project`, `.cproject`, `.settings/`, `qnx/momentics/`) is versioned.
3. **Can macOS or CI verify the integration without QNX SDP 8.0?**  
   Yes — run `./tools/verify-phase0.sh` and `./qnx/momentics/verify-fresh-clone.sh`. Full QNX SDP 8.0 target compilation & live target debugging remain an explicit QNX workstation gate.

---

## 9. Developer Onboarding Checklist

1. Clone repository cleanly (`git clone <url> PROJECT_FIRE`).
2. Source QNX SDP 8.0 (`source <QNX_SDP_8_0>/qnxsdp-env.sh`).
3. Verify locally: `./tools/verify-phase0.sh` and `./qnx/momentics/verify-fresh-clone.sh`.
4. Open IDE via `./qnx/momentics/open-momentics.sh` (or **File -> Import -> Existing Projects into Workspace**).
5. Select `QNX aarch64` (hardware/QEMU) or `Host` (host tests), press **Ctrl+B**, and run `All_QNX_Services_qnx_aarch64` or `FireVision_Test_Suite_host_ctest`.
