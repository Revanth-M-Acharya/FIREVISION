# Phase 2.9.11.5 Verification — Launch Manager

**Branch:** `phase-2.9.11.5/launch-manager`  
**Scope:** Complete dependency-ordered Eclipse Launch Manager configurations, automatic delays, preflight failure detection, profiling/debug/restart workflows, and Phase 3 Mission Core readiness without replacing existing `.launch` files.

## 1. Deliverables Created / Updated

- [`manage-service.sh`](../../qnx/momentics/launches/manage-service.sh) — Failure-detecting preflight (`FAILURE_DETECTED` / `PREFLIGHT_OK`), Mission Core placeholder readiness (`check-mission-core`), single-service verification (`run-single`), and QNX target service restart (`restart`).
- Added service launch groups & workflow launchers inside `qnx/momentics/launches/`:
  - `Preflight_Service_Check.launch`, `Mission_Core_Readiness_Check.launch`, `Profile_BuildingStateService_qnx_aarch64.launch`, `Individual_Service_qnx_aarch64.launch`, `Restart_Service_qnx_aarch64.launch`
  - `Group_Logger_qnx_aarch64.launch`, `Group_Configuration_qnx_aarch64.launch`, `Group_IPC_qnx_aarch64.launch`, `Group_Building_State_qnx_aarch64.launch`, `Group_Watchdog_qnx_aarch64.launch`, `Group_Mission_Core_qnx_aarch64.launch`, `Group_Debug_Service_qnx_aarch64.launch`, `Group_Profile_Service_qnx_aarch64.launch`, `Group_Restart_Service_qnx_aarch64.launch`
  - Enhanced `All_QNX_Services_qnx_aarch64.launch` with `OUTPUT_REGEXP` (`.*PREFLIGHT_OK.*`) failure gate and `1s` inter-service startup delays.
- Updated [`qnx/momentics/README.md`](../../qnx/momentics/README.md) and [`momentics-import-guide.md`](../development/momentics-import-guide.md).

## 2. Verification & Open Gate

- Validated XML schema and every child launch reference across all `25` `.launch` configurations (`0` broken references, `0` hardcoded paths).
- Verified `manage-service.sh` failure detection on missing binaries (exits `1` with `FAILURE_DETECTED`) and success against `Host` binaries (`PREFLIGHT_OK`), `check-mission-core`, and `run-single`.
- `./tools/verify-phase0.sh` (`29/29` CTest) and fresh clone validation executed cleanly. Live target service startup/restart remains an open gate until run on a QNX SDP 8.0 target / QEMU instance.
