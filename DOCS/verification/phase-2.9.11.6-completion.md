# Phase 2.9.11.6 Verification — Workspace Automation

**Branch:** `phase-2.9.11.6/workspace-automation`  
**Scope:** Automated project-scoped & workspace-scoped configuration for preferences, formatter, indexer, compiler settings, build variables, working sets, code templates, search scopes, task tags, and Team settings.

## 1. Deliverables Created / Updated

- **Automatic Project Settings (`.settings/`):**
  - [`org.eclipse.cdt.core.prefs`](../../.settings/org.eclipse.cdt.core.prefs) — Fast indexer, CDT C++17 formatter (`4` spaces, `100` column split, `end_of_line` braces matching `.clang-format`), and task tags (`FIXME`, `SAFETY`, `OPEN_GATE`, `QNX_ONLY`, `NO_FALLBACK`, `REVIEW`).
  - [`org.eclipse.cdt.ui.prefs`](../../.settings/org.eclipse.cdt.ui.prefs) — Binds `_FireVision_Cpp17` formatter profile and migrated code template settings.
  - [`org.eclipse.core.runtime.prefs`](../../.settings/org.eclipse.core.runtime.prefs) — Enforces POSIX `\n` line endings.
  - [`org.eclipse.team.core.prefs`](../../.settings/org.eclipse.team.core.prefs) — Excludes `build`, `.metadata`, `node_modules`, `__pycache__`, and `compile_commands.json` in Eclipse Team.
- **Portable Build Variables ([`.cproject`](../../.cproject)):** Added `<macros>` (`FIREVISION_ROOT`, `FIREVISION_BUILD_DIR`, `FIREVISION_CONFIG_NAME`, `FIREVISION_TARGET_ARCH`, `FIREVISION_DEPLOY_DIR`) to all `10` configurations.
- **Workspace Templates & Auto-Seeder (`qnx/momentics/workspace/`):**
  - [`firevision-workspace.epf`](../../qnx/momentics/workspace/firevision-workspace.epf)
  - [`formatter-profile.xml`](../../qnx/momentics/workspace/formatter-profile.xml)
  - [`code-templates.xml`](../../qnx/momentics/workspace/code-templates.xml)
  - [`working-sets.xml`](../../qnx/momentics/workspace/working-sets.xml)
  - [`search-scopes.xml`](../../qnx/momentics/workspace/search-scopes.xml)
  - [`bootstrap-workspace.sh`](../../qnx/momentics/workspace/bootstrap-workspace.sh) wired automatically into [`open-momentics.sh`](../../qnx/momentics/open-momentics.sh).

## 2. Verification Results

- Validated XML schema across all workspace XMLs and `.cproject` `<macros>` across all `10` configurations (`0` errors, `0` hardcoded user paths).
- Executed `bootstrap-workspace.sh` against a clean temporary workspace directory and verified generated `.metadata/.plugins/org.eclipse.core.runtime/.settings/*.prefs` and `workingsets.xml`.
- Executed `./tools/verify-phase0.sh` (`29/29` CTest) and fresh clone check cleanly.
