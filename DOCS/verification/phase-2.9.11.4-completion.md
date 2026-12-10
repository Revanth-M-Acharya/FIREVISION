# Phase 2.9.11.4 Verification — Debugger Integration

**Branch:** `phase-2.9.11.4/debugger-integration`  
**Scope:** Production-grade DSF-GDB debugger settings, QNX remote attach configurations, Python pretty printers, shared-library symbol resolution, source lookup, multi-thread/multi-process tracking, and Neutrino signal handling.

## 1. Deliverables Created / Updated

- [`qnx-gdbinit`](../../qnx/momentics/debug/qnx-gdbinit) — GDB initialization loaded via `org.eclipse.cdt.dsf.gdb.GDB_INIT`: pretty printing, 128-frame backtraces (`past-main on`), multi-thread event reporting (`scheduler-locking off`), multi-process fork/exec tracking (`detach-on-fork off`, `follow-fork-mode child`), pending shared-lib breakpoints, explicit Neutrino signal policy (`SIGPIPE`, `SIGUSR1`, `SIGUSR2`, `SIGTERM`, fatal fault signals), and FireVision pretty-printer loading.
- [`firevision_printers.py`](../../qnx/momentics/debug/firevision_printers.py) — GDB Python pretty-printers for `TypedId<Tag>`, `Duration`, `Timestamp`, `Point3D`, `Vector3D`, and `Status`.
- [`auto-attach.sh`](../../qnx/momentics/debug/auto-attach.sh) — Remote GDB attach script connecting `ntoaarch64-gdb`/`ntox86_64-gdb` via `qconn`.
- Updated all `6` QNX application `.launch` files in `qnx/momentics/launches/` with `DEBUG_NAME`, `GDB_INIT`, `AUTO_SOLIB=true`, `SOLIB_PATH`, `DEBUGGER_STOP_AT_MAIN=true`, `REMOTE_TIMEOUT`, `source_locator_id`, and `source_locator_memento`.
- Added `3` `com.qnx.tools.ide.qde.launch.qnxAttach` configurations (`BuildingStateService_qnx_aarch64_Attach.launch`, `LoggerService_qnx_aarch64_Attach.launch`, `HealthMonitorService_qnx_aarch64_Attach.launch`).
- Updated [`qnx/momentics/README.md`](../../qnx/momentics/README.md) and [`momentics-import-guide.md`](../development/momentics-import-guide.md).

## 2. Verification & Open Gate

- Validated Python syntax of `firevision_printers.py`, XML schema & escaped `source_locator_memento` across all `11` `.launch` files, and `./tools/verify-phase0.sh` (`29/29` CTest).
- Live `ntoaarch64-gdb` / `ntox86_64-gdb` session attachment against a QNX target remains an open gate on macOS host (`QNX_HOST`/`QNX_TARGET` unavailable).
