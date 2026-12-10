# Phase 2.9.11.8 Verification — Deployment Automation

**Branch:** `phase-2.9.11.8/deployment-automation`  
**Scope:** One-click 7-stage deployment (`Build -> Upload -> Deploy -> Launch -> Attach Debugger -> Collect Logs -> Return Status`) across `Local`, `QEMU`, `Remote Hardware`, and `Network` modes.

## 1. Deliverables Created / Updated

- [`deploy.sh`](../../qnx/momentics/deploy/deploy.sh) & [`deploy/README.md`](../../qnx/momentics/deploy/README.md)
- One-click Momentics deployment launchers inside `qnx/momentics/launches/`:
  - [`Deploy_Local_Smoke.launch`](../../qnx/momentics/launches/Deploy_Local_Smoke.launch)
  - [`Deploy_QEMU_QNX.launch`](../../qnx/momentics/launches/Deploy_QEMU_QNX.launch)
  - [`Deploy_Remote_Hardware_QNX.launch`](../../qnx/momentics/launches/Deploy_Remote_Hardware_QNX.launch)
  - [`Deploy_Network_QNX.launch`](../../qnx/momentics/launches/Deploy_Network_QNX.launch)
- Updated [`qnx/momentics/README.md`](../../qnx/momentics/README.md).

## 2. Verification & Open Gate

- Executed `./qnx/momentics/deploy/deploy.sh --mode local --verify-smoke`, verifying full 7-stage execution (CMake `Host` build, `5` staged binaries + `development.conf`, smoke CTest verification, collected logs, and `status.json` generation with exit code `0`).
- Validated XML schema across all `4` `Deploy_*.launch` files and executed `./tools/verify-phase0.sh` (`29/29` CTest) + fresh clone check. Live remote QNX `QEMU`/`Hardware`/`Network` upload & attach remain an open gate until run with QNX SDP 8.0 and a remote `qconn`/SSH target.
