# Phase 2.9.11.9 Verification — Fresh Clone Rehearsal

**Branch:** `phase-2.9.11.9/fresh-clone-verification`  
**Automated Rehearsal Script:** [`verify-fresh-clone.sh`](../../qnx/momentics/verify-fresh-clone.sh)  
**Outcome:** **PASS** — Zero manual edits or manual IDE configurations required (`100%` `29/29` CTest inside fresh clone; QNX SDP 8.0 target cross-compile remains an open gate on macOS host).

## Step-by-Step Rehearsal Trace

| Step | Action Executed by `verify-fresh-clone.sh` | Observed Output / Result |
|---|---|---|
| **1. Temporary Workspace & Clone** | Created isolated `mktemp -d` directories (`workspace/`, `PROJECT_FIRE/`) and executed `git clone --quiet --branch phase-2.9.11.9/fresh-clone-verification`. | Clean isolated checkout verified cleanly with `trap` teardown. |
| **2. Workspace Import & Metadata** | Ran `qnx/momentics/workspace/bootstrap-workspace.sh "$TMP_WS"` and checked `.project`, `.cproject`, `.settings/*`, and workspace `.metadata/.plugins/*`. | Seeded `10` Eclipse plugin `.prefs` files + `workingsets.xml` without touching repository files. |
| **3. Eclipse XML & QNX Fail-Fast Check** | Validated `.project`, `.cproject` (`10` configs), all `34` `.launch` files, and confirmed `cmake -DCONFIG="QNX aarch64" -P momentics-build.cmake` refuses silent host fallback when `QNX_HOST` is unset. | `Verified 10 build configurations and 34 launch configurations.` (`0` XML errors). |
| **4. Build via Momentics CMake Bridge** | Executed `cmake -DCONFIG=Host -P qnx/momentics/momentics-build.cmake` cleanly inside the fresh clone. | Configured `host-only-debug` automatically and built all `18` shared libraries, `5` services, and `29` test binaries (`0` errors). |
| **5. Preflight & 7-Stage Deployment** | Executed `./qnx/momentics/launches/manage-service.sh preflight host-only-debug` and `./qnx/momentics/deploy/deploy.sh --mode local --verify-smoke --skip-build`. | Verified all `5` service binaries + `config/development.conf`, staged deployment bundle, executed smoke tests, collected logs, and emitted `status.json` (`status: "PASS"`, `open_gates_count: 0`). |
| **6. Debugger Verification** | Executed `lldb -b -o "breakpoint set --name main" ... build/host-only-debug/qnx/building-state/BuildingStateService`. | Verified DWARF debug symbol & source line binding: `Breakpoint 1: where = BuildingStateService`main + 44 at main.cpp:4:48`. |
| **7. Full CTest Execution** | Executed `ctest --preset host-only-debug --output-on-failure` inside the fresh clone. | **PASS — `29/29` (`100%`, `17.14 sec`)** with zero failed or skipped tests. |

## Open Gates (Host Limitation)

- Execution inside physical QNX Momentics IDE GUI (`qde`) and `qnx-sdp8-aarch64` / `qnx-sdp8-x86_64` QNX target deployment/GDB attach (`ntoaarch64-gdb`) remain open until executed on a host with QNX SDP 8.0 and a QNX target/QEMU image available.
