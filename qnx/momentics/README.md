# QNX Momentics IDE Integration (`qnx/momentics/`)

FireVision includes portable, pre-configured **QNX Momentics IDE (QNX SDP 8.0)** metadata rooted at the repository top level (`CMakeLists.txt` remains the canonical build system; zero duplicated build logic).

## Committed Integration Assets

- [`.project`](../../.project) — Eclipse project definition (`FireVision`) with C/C++, Managed Make, Scanner Config, and QNX QDE (`com.qnx.tools.ide.qde.core.qnxnature`) natures.
- [`.cproject`](../../.cproject) — `9` native QNX SDP 8.0 build configurations exposed in **Project Properties -> C/C++ Build** (`Unix Makefiles` + `qcc`/`q++`, zero Visual Studio/MSVC/host fallback):
  - `QNX aarch64` *(default active)* -> `build/qnx-sdp8-aarch64/`
  - `QNX x86_64` -> `build/qnx-sdp8-x86_64/`
  - `Debug`, `Release`, `Profile`, `Coverage`, `ASan`, `UBSan`, `TSan` -> `build/momentics-<config>/`
- [`.settings/`](../../.settings/org.eclipse.cdt.core.prefs) — Project-scoped auto-imported settings covering UTF-8 + LF endings, CDT Fast Indexer, formatter (`4` spaces, `100` cols), task tags (`SAFETY`, `OPEN_GATE`, `QNX_ONLY`, `NO_FALLBACK`), compiler scanner settings (`language.settings.xml`), code template flags (`org.eclipse.cdt.ui.prefs`), and Team ignores (`org.eclipse.team.core.prefs`).
- [`workspace/`](workspace/firevision-workspace.epf) — Automatic workspace bootstrapper (`bootstrap-workspace.sh`), working sets (`working-sets.xml`), formatter profile (`formatter-profile.xml`), C++ code templates (`code-templates.xml`), and search scopes (`search-scopes.xml`).
- [`wizards/`](wizards/README.md) — Scaffolding wizards (`firevision_wizard.py` + `Wizard_New_*.launch`) to create a new Service, IPC, Module, Test, or Library and automatically register CMake, `.cproject`, and docs.
- [`deploy/`](deploy/README.md) — One-click 7-stage deployment automation (`deploy.sh` + `Deploy_*.launch`) supporting `Local`, `QEMU`, `Hardware`, and `Network` targets.
- [`verify-fresh-clone.sh`](verify-fresh-clone.sh) — End-to-end automated rehearsal validating clean clone, workspace bootstrap, build, deploy, debugger symbol resolution, and full `CTest`.
- [`momentics-build.cmake`](momentics-build.cmake) — Cross-platform CMake script invoked by `.cproject` to run canonical `cmake --preset` and `cmake --build --preset` automatically on first build.
- [`launches/`](launches/All_QNX_Services_qnx_aarch64.launch) — Pre-configured individual run/debug/attach/profile/restart launches plus dependency-ordered Launch Groups (`Group_Logger`, `Group_Configuration`, `Group_IPC`, `Group_Building_State`, `Group_Watchdog`, `Group_Mission_Core`, `Group_Debug_Service`, `Group_Profile_Service`, `Group_Restart_Service`, `All_QNX_Services`) gated by [`manage-service.sh`](launches/manage-service.sh) preflight failure detection.
- [`debug/qnx-gdbinit`](debug/qnx-gdbinit), [`debug/firevision_printers.py`](debug/firevision_printers.py), [`debug/auto-attach.sh`](debug/auto-attach.sh) — DSF-GDB initialization, FireVision domain pretty-printers, Neutrino signal policy, multi-process fork tracking, and CLI remote attach helper.
- [`targets/qnx-sdp8-targets.xml`](targets/qnx-sdp8-targets.xml) — Portable QNX Target Navigator & `qconn` profiles (`aarch64le`, `x86_64`, hardware via `$QNX_TARGET_HOST`, staging `/tmp/firevision`).
- [`targets/qnx-target-navigator.epf`](targets/qnx-target-navigator.epf) — Target Navigator & automatic deployment Eclipse preferences.
- [`targets/check-qconn-target.sh`](targets/check-qconn-target.sh) — Portable `qconn` connectivity preflight probe.
- [`workspace-prefs.epf`](workspace-prefs.epf) — Importable Eclipse workspace preferences matching `.editorconfig` and `.clang-format`.
- [`open-momentics.sh`](open-momentics.sh) — Convenience launcher script validating `qnxsdp-env.sh` and opening Momentics on this repository.

## Documentation

- Complete reference: [Native QNX Momentics Integration Guide](../../DOCS/development/native-momentics-integration.md)
- Quick import walkthrough: [Step-by-Step QNX Momentics Import Guide](../../DOCS/development/momentics-import-guide.md)
- Verification summary: [Phase 2.9.11 Completion & Handoff](../../DOCS/verification/phase-2.9.11-completion-and-handoff.md)
