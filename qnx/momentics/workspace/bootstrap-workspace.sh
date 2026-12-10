#!/usr/bin/env bash
set -euo pipefail

# Seeds any fresh QNX Momentics / Eclipse CDT workspace directory with
# FireVision's portable preferences, working sets, formatter, code templates,
# task tags, team ignore patterns, search defaults, and Target Navigator prefs.
#
# Usage:
#   ./qnx/momentics/workspace/bootstrap-workspace.sh [workspace_dir]

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WORKSPACE_DIR="${1:-${HOME}/firevision-momentics-workspace}"

RUNTIME_SETTINGS="${WORKSPACE_DIR}/.metadata/.plugins/org.eclipse.core.runtime/.settings"
WORKBENCH_DIR="${WORKSPACE_DIR}/.metadata/.plugins/org.eclipse.ui.workbench"

mkdir -p "$RUNTIME_SETTINGS" "$WORKBENCH_DIR"

python3 - "$SCRIPT_DIR" "$RUNTIME_SETTINGS" <<'PY'
import pathlib, sys

script_dir = pathlib.Path(sys.argv[1])
settings_dir = pathlib.Path(sys.argv[2])

epf_files = [
    script_dir / "firevision-workspace.epf",
    script_dir.parent / "targets" / "qnx-target-navigator.epf",
]

per_plugin = {}
for epf in epf_files:
    if not epf.is_file():
        continue
    for raw_line in epf.read_text(encoding="utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#") or not line.startswith("/instance/"):
            continue
        rest = line[len("/instance/"):]
        plugin, keyval = rest.split("/", 1)
        per_plugin.setdefault(plugin, {})
        key, val = keyval.split("=", 1)
        per_plugin[plugin][key] = val

for plugin, kv in sorted(per_plugin.items()):
    out = ["eclipse.preferences.version=1"] + [f"{k}={v}" for k, v in sorted(kv.items())]
    (settings_dir / f"{plugin}.prefs").write_text("\n".join(out) + "\n", encoding="utf-8")

print(f"Seeded {len(per_plugin)} Eclipse plugin preference files into {settings_dir}")
PY

cp "$SCRIPT_DIR/working-sets.xml" "$WORKBENCH_DIR/workingsets.xml"
cp "$SCRIPT_DIR/formatter-profile.xml" "$WORKBENCH_DIR/firevision-formatter-profile.xml"
cp "$SCRIPT_DIR/code-templates.xml" "$WORKBENCH_DIR/firevision-code-templates.xml"

echo "PASS: Bootstrapped portable Momentics workspace at $WORKSPACE_DIR"
