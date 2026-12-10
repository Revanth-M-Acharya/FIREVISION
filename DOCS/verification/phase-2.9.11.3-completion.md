# Phase 2.9.11.3 Verification — Target Navigator Integration

**Branch:** `phase-2.9.11.3/target-navigator-integration`  
**Scope:** Portable QNX Target Navigator, `qconn` connection profiles, automatic executable + config upload (`AUTO_UPLOAD` + `EXTRA_FILES`), working directories, and environment variables across all QNX `.launch` files.

## 1. Deliverables Created / Updated

- [`qnx-sdp8-targets.xml`](../../qnx/momentics/targets/qnx-sdp8-targets.xml) — Portable target and `qconn` profiles (`firevision-qnx8-aarch64-qemu`, `firevision-qnx8-x86_64-qemu`, `firevision-qnx8-hardware` parameterized with `${env_var:QNX_TARGET_HOST}`) defining `/tmp/firevision` staging and runtime environment variables.
- [`qnx-target-navigator.epf`](../../qnx/momentics/targets/qnx-target-navigator.epf) — Target Navigator `qconn` port/timeout and default auto-upload preferences.
- [`check-qconn-target.sh`](../../qnx/momentics/targets/check-qconn-target.sh) — Non-destructive TCP preflight check for `qconn` endpoints (`$QNX_TARGET_HOST:8000`).
- Updated all `6` QNX service launch configurations (`LoggerService_qnx_aarch64`, `ConfigurationService_qnx_aarch64`, `IPCService_qnx_aarch64`, `BuildingStateService_qnx_aarch64`, `HealthMonitorService_qnx_aarch64`, `BuildingStateService_qnx_x86_64`) with `EXTRA_FILES` (`${workspace_loc:/FireVision}/config/development.conf -> /tmp/firevision/development.conf`), `AUTO_UPLOAD=true`, `UPLOAD_LOCATION=/tmp/firevision`, `WORKING_DIRECTORY=/tmp/firevision`, and portable environment variables (`FIREVISION_CONFIG_PATH`, `FIREVISION_DEPLOY_DIR`, `LD_LIBRARY_PATH`).
- Updated [`qnx/momentics/README.md`](../../qnx/momentics/README.md) and [`momentics-import-guide.md`](../development/momentics-import-guide.md).

## 2. Verification & Open Gate

- Validated `qnx-sdp8-targets.xml` and all `8` `.launch` files (confirming `EXTRA_FILES`, `AUTO_UPLOAD`, `UPLOAD_LOCATION`, `WORKING_DIRECTORY`, runtime env vars, and zero hardcoded paths).
- Verified `check-qconn-target.sh` TCP probe behavior (returns `0` when port is reachable, `OPEN GATE` exit code `2` when closed/unreachable).
- `./tools/verify-phase0.sh` (`29/29` CTest) and fresh clone check executed cleanly. Live `qconn` target upload remains an open gate until run with an active QNX SDP 8.0 target / QEMU image.
