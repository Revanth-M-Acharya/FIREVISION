# FireVision QNX Momentics IDE — Step-by-Step Import & Debug Guide

**Target Platform:** QNX SDP 8.0 (QNX Neutrino RTOS — `aarch64le` & `x86_64`)  
**Canonical Build System:** Root [CMakeLists.txt](../../CMakeLists.txt) + [CMakePresets.json](../../CMakePresets.json)  
**Repository Root Metadata:** [`.project`](../../.project), [`.cproject`](../../.cproject), [`.settings/`](../../.settings/org.eclipse.cdt.core.prefs)

This guide explains how a fresh clone of `PROJECT_FIRE` opens directly inside **QNX Momentics IDE** with zero manual CMake/compiler setup while keeping CMake as the single source of truth. For complete architecture diagrams, DSF-GDB debugger settings, deployment automation, scaffolding wizards, troubleshooting, and FAQ, see [Native QNX Momentics Integration Guide](native-momentics-integration.md).

---

## 1. Prerequisites

1. **QNX Software Development Platform (SDP) 8.0** installed with QNX Momentics IDE (`qde`).
2. **CMake >= 3.23** installed and available on `PATH` inside the shell that launches Momentics.
3. A **QNX SDP 8.0 target** (physical hardware board or QEMU VM) running `qconn` (default port `8000`) and `pdebug` for live target deployment and GDB debugging.

---

## 2. Clone & Source QNX Environment

Clone the repository and initialize QNX SDP 8.0 environment variables **before** starting Momentics so `QNX_HOST`, `QNX_TARGET`, `qcc`, and `q++` are visible to CMake:

```sh
git clone <repository-url> PROJECT_FIRE
cd PROJECT_FIRE
source /path/to/qnx800/qnxsdp-env.sh
```

Ensure `cmake --version` reports `3.23` or higher and `qcc -V` succeeds in that terminal.

---

## 3. Open & Import Directly Into QNX Momentics IDE

### Option A — Automated CLI Launch (Recommended on Linux QNX Hosts)

```sh
./qnx/momentics/open-momentics.sh
```

This validates `QNX_HOST` and `QNX_TARGET`, opens an external workspace (kept out of git at `~/firevision-momentics-workspace`), and imports the `FireVision` repository root automatically.

### Option B — GUI Import From Any Fresh Workspace

1. Launch Momentics from your sourced terminal (`qde &`).
2. Choose an external workspace folder outside `PROJECT_FIRE` (or let `.metadata/` stay gitignored).
3. Select **File -> Import... -> General -> Existing Projects into Workspace** and click **Next**.
4. Set **Select root directory** to your cloned `PROJECT_FIRE` folder.
5. Confirm **`FireVision`** appears checked in the Projects list (leave **Copy projects into workspace** unchecked).
6. Click **Finish**.

### Automatic Project & Workspace Settings

Project-level settings under [`.settings/`](../../.settings/org.eclipse.cdt.core.prefs) and build variables inside [`.cproject`](../../.cproject) (`FIREVISION_ROOT`, `FIREVISION_BUILD_DIR`, `FIREVISION_CONFIG_NAME`, `FIREVISION_TARGET_ARCH`, `FIREVISION_DEPLOY_DIR`) import **automatically** when opening `FireVision` in any fresh workspace (formatter, indexer, task tags, code-template settings, UTF-8/LF, and Team ignores).

To seed workspace-wide Working Sets, Search Scopes, Target Navigator defaults, and Preferences before or without opening GUI dialogs, run `./qnx/momentics/open-momentics.sh` (which runs `./qnx/momentics/workspace/bootstrap-workspace.sh`) or import `qnx/momentics/workspace/firevision-workspace.epf` via **File -> Import... -> General -> Preferences**.

---

## 4. Build Configurations & Canonical CMake Delegation

Ten build configurations appear automatically under **Project -> Build Configurations -> Set Active** and **Project Properties -> C/C++ Build**, delegating cleanly to [CMakeLists.txt](../../CMakeLists.txt) and [CMakePresets.json](../../CMakePresets.json):

| Momentics Configuration | CMake Preset / Profile | Output Directory | Target |
|---|---|---|---|
| `QNX aarch64` *(default)* | `qnx-sdp8-aarch64` preset | `build/qnx-sdp8-aarch64/` | QNX SDP 8.0 AArch64 (`qcc`/`q++`) |
| `QNX x86_64` | `qnx-sdp8-x86_64` preset | `build/qnx-sdp8-x86_64/` | QNX SDP 8.0 x86_64 (`qcc`/`q++`) |
| `Host` | `host-only-debug` preset | `build/host-only-debug/` | Host non-QNX check |
| `Debug` | `CMAKE_BUILD_TYPE=Debug` | `build/momentics-debug/` | QNX (if sourced) or Host Debug |
| `Release` | `CMAKE_BUILD_TYPE=Release` | `build/momentics-release/` | QNX (if sourced) or Host Release (`-O3`) |
| `Profile` | `RelWithDebInfo` + `-fno-omit-frame-pointer` | `build/momentics-profile/` | System Profiler / Sampling builds |
| `Coverage` | `Debug` + `--coverage` | `build/momentics-coverage/` | Code coverage (`gcov`/`llvm-cov`) |
| `ASan` | `Debug` + `-fsanitize=address` | `build/momentics-asan/` | AddressSanitizer |
| `UBSan` | `Debug` + `-fsanitize=undefined` | `build/momentics-ubsan/` | UndefinedBehaviorSanitizer |
| `TSan` | `Debug` + `-fsanitize=thread` | `build/momentics-tsan/` | ThreadSanitizer |

1. Press **Ctrl+B** (or **Project -> Build Project**).
2. Momentics invokes `cmake -DCONFIG="<active>" -P qnx/momentics/momentics-build.cmake`, which automatically configures CMake on a fresh clone if `CMakeCache.txt` does not yet exist and builds in parallel.
3. All `18` `shared/*` libraries, `5` native QNX services, and `29` CTest executables build cleanly into their corresponding `build/<dir>/` folder using canonical `CMakeLists.txt` rules.
4. **Project -> Clean** delegates directly to `cmake --build ... --target clean`.

---

## 5. QNX Target Connection Setup

1. Open **Window -> Show View -> Other... -> QNX -> QNX Targets** (Target Navigator).
2. Optional: Import target navigator defaults via **File -> Import... -> General -> Preferences** -> `qnx/momentics/targets/qnx-target-navigator.epf`.
3. Click **Add QNX Target** matching the portable profiles in [`qnx-sdp8-targets.xml`](../../qnx/momentics/targets/qnx-sdp8-targets.xml):
   - **Target Name:** `default` (or mark your active QEMU/hardware target as default)
   - **Host IP:** `${QNX_TARGET_HOST}` or `127.0.0.1` for local QEMU port-forwarded `qconn`
   - **Port:** `8000` (`qconn`)
4. **Automatic Upload & Environment:** All QNX `.launch` configurations automatically upload the service ELF binary **plus** `config/development.conf` into `/tmp/firevision/`, set working directory `/tmp/firevision`, and export `FIREVISION_CONFIG_PATH`, `FIREVISION_DEPLOY_DIR`, and `LD_LIBRARY_PATH` without hardcoded host paths.
5. Verify target reachability from terminal anytime via `./qnx/momentics/targets/check-qconn-target.sh` (defaults to `127.0.0.1:8000` or `$QNX_TARGET_HOST`).

---

## 6. Running & Debugging FireVision QNX Services

Shared launch configurations in `qnx/momentics/launches/` are automatically discovered in **Run -> Run Configurations...** and **Run -> Debug Configurations...**:

| Launch Configuration | Binary Launched | Purpose |
|---|---|---|
| `LoggerService_qnx_aarch64` | `build/qnx-sdp8-aarch64/qnx/logger/LoggerService` | Black Box / structured logging service |
| `ConfigurationService_qnx_aarch64` | `build/qnx-sdp8-aarch64/qnx/config-service/ConfigurationService` | Validated configuration service |
| `IPCService_qnx_aarch64` | `build/qnx-sdp8-aarch64/qnx/ipc-service/IPCService` | QNX Neutrino native IPC coordination |
| `BuildingStateService_qnx_aarch64` | `build/qnx-sdp8-aarch64/qnx/building-state/BuildingStateService` | Building State Model (BSM) engine service |
| `HealthMonitorService_qnx_aarch64` | `build/qnx-sdp8-aarch64/qnx/watchdog/HealthMonitorService` | Heartbeat & supervision watchdog |
| `BuildingStateService_qnx_x86_64` | `build/qnx-sdp8-x86_64/qnx/building-state/BuildingStateService` | BSM service on QNX x86_64 VM |
| `LoggerService_qnx_x86_64` | `build/qnx-sdp8-x86_64/qnx/logger/LoggerService` | Black Box / structured logging service on QNX x86_64 |
| `ConfigurationService_qnx_x86_64` | `build/qnx-sdp8-x86_64/qnx/config-service/ConfigurationService` | Validated configuration service on QNX x86_64 |
| `IPCService_qnx_x86_64` | `build/qnx-sdp8-x86_64/qnx/ipc-service/IPCService` | QNX Neutrino native IPC coordination on QNX x86_64 |
| `HealthMonitorService_qnx_x86_64` | `build/qnx-sdp8-x86_64/qnx/watchdog/HealthMonitorService` | Heartbeat & supervision watchdog on QNX x86_64 |
| `All_QNX_Services_qnx_x86_64` | Launch Group (`Preflight_Service_Check_x86_64` + all `5` x86_64 services) | Full x86_64 QNX service stack in dependency order |
| `BuildingStateService_qnx_aarch64_Attach` | Running target `BuildingStateService` | Remote attach (`qnxAttach`) via `qconn` |
| `LoggerService_qnx_aarch64_Attach` | Running target `LoggerService` | Remote attach (`qnxAttach`) via `qconn` |
| `HealthMonitorService_qnx_aarch64_Attach` | Running target `HealthMonitorService` | Remote attach (`qnxAttach`) via `qconn` |
| `All_QNX_Services_qnx_aarch64` | Launch Group (preflight + all `5` services in dependency order) | Launches core stack with `1s` delays & failure gating |
| `Group_Logger_qnx_aarch64` | Preflight + `LoggerService` | Ordered logger stack |
| `Group_Configuration_qnx_aarch64` | Preflight + `Logger` -> `ConfigurationService` | Ordered configuration stack |
| `Group_IPC_qnx_aarch64` | Preflight + `Logger` -> `Config` -> `IPCService` | Ordered IPC stack |
| `Group_Building_State_qnx_aarch64` | Preflight + `Logger` -> `Config` -> `IPC` -> `BuildingStateService` | Ordered BSM stack |
| `Group_Watchdog_qnx_aarch64` | Preflight + full `5`-service stack | Ordered supervision watchdog stack |
| `Group_Mission_Core_qnx_aarch64` | Full Phase 2 stack + `Mission_Core_Readiness_Check` | Phase 3 MOC launch readiness group |
| `Group_Debug_Service_qnx_aarch64` | `Logger`/`Config`/`IPC` (run) + `BuildingState` (debug) + `Watchdog` (run) | Launches dependencies then debugs BSM |
| `Group_Profile_Service_qnx_aarch64` | Dependencies + `Profile_BuildingStateService_qnx_aarch64` | Profiles `BuildingStateService` (`momentics-profile`) |
| `Group_Restart_Service_qnx_aarch64` | `Preflight_Service_Check` + `Restart_Service_qnx_aarch64` | Clean target stop/relaunch workflow |
| `Individual_Service_qnx_aarch64` | Interactive single-service selector (`manage-service.sh`) | Validates & targets one selected service |
| `FireVision_Test_Suite_host_ctest` | `ctest --preset host-only-debug --output-on-failure` | Runs all `29` host unit & stress tests |

To debug any service live on the QNX target:
1. Select the service under **Debug Configurations -> C/C++ QNX Application** (or **C/C++ QNX Attach to Remote Process** to attach automatically to running daemons, or invoke `./qnx/momentics/debug/auto-attach.sh <Service>`).
2. All QNX debug launches pre-configure `${env_var:QNX_HOST}/usr/bin/nto*-gdb`, `SOLIB_PATH`, `AUTO_SOLIB=true`, `FireVision` CDT source lookup, and [`qnx-gdbinit`](../../qnx/momentics/debug/qnx-gdbinit) (enabling FireVision Python pretty-printers, 128-frame thread backtraces, multi-process fork tracking, and Neutrino signal policies).
3. Click **Debug** — Momentics uploads the ELF binary to `/tmp/firevision`, attaches `nto*-gdb`, and stops cleanly at `main()` or any breakpoint across `qnx/`, `shared/`, and `tests/`.

---

## 7. Fresh-Clone Automated Verification

To verify without Momentics GUI that the canonical CMake bridge and metadata match a clean clone:

```sh
# 1. Confirm host-only preset configures, builds, and passes CTest via Momentics bridge script
cmake -DPRESET=host-only-debug -P qnx/momentics/momentics-build.cmake
ctest --preset host-only-debug --output-on-failure
cmake -DPRESET=host-only-debug -P qnx/momentics/momentics-build.cmake clean

# 2. Confirm QNX preset fails fast without silent host fallback when QNX_HOST is unset
cmake -DPRESET=qnx-sdp8-aarch64 -P qnx/momentics/momentics-build.cmake
```
