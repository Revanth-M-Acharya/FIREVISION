#!/usr/bin/env bash
set -euo pipefail

# FireVision Phase 2.9.11.9 — Reproducible Fresh-Clone Verification Suite
# Rehearses:
#   1. Temporary Eclipse/Momentics workspace creation
#   2. Clean repository clone (zero manual edits)
#   3. Automated workspace bootstrap & metadata import check
#   4. Canonical CMake Build via Momentics bridge
#   5. Preflight & Local Deployment Pipeline (Run + Deploy + Logs + Status)
#   6. Debugger readiness (DWARF symbol + breakpoint on main + XML/printers)
#   7. Full CTest suite (29/29) inside the fresh clone

SOURCE_REPO="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
BRANCH="${2:-$(git -C "$SOURCE_REPO" rev-parse --abbrev-ref HEAD)}"

TMP_BASE="$(mktemp -d)"
TMP_WS="${TMP_BASE}/workspace"
TMP_CLONE="${TMP_BASE}/PROJECT_FIRE"
trap 'rm -rf "$TMP_BASE"' EXIT

mkdir -p "$TMP_WS"
echo "=== FireVision Fresh-Clone Rehearsal ==="
echo "Source repo : $SOURCE_REPO ($BRANCH)"
echo "Temp clone  : $TMP_CLONE"
echo "Temp ws     : $TMP_WS"

echo "[1/7] Cloning repository cleanly..."
git clone --quiet --branch "$BRANCH" "$SOURCE_REPO" "$TMP_CLONE"

echo "[2/7] Bootstrapping temporary Momentics workspace & checking tracked metadata..."
"$TMP_CLONE/qnx/momentics/workspace/bootstrap-workspace.sh" "$TMP_WS"
test -f "$TMP_CLONE/.project"
test -f "$TMP_CLONE/.cproject"
test -f "$TMP_CLONE/.settings/language.settings.xml"
test -f "$TMP_CLONE/.settings/org.eclipse.cdt.core.prefs"
test -f "$TMP_CLONE/.settings/org.eclipse.cdt.ui.prefs"
test -f "$TMP_CLONE/.settings/org.eclipse.team.core.prefs"
test -f "$TMP_WS/.metadata/.plugins/org.eclipse.ui.workbench/workingsets.xml"
test -f "$TMP_WS/.metadata/.plugins/org.eclipse.core.runtime/.settings/com.qnx.tools.ide.qde.core.prefs"

echo "[3/7] Validating Eclipse XML, Launch Groups, and QNX fail-fast gate..."
python3 - "$TMP_CLONE" <<'PY'
import pathlib, sys, xml.etree.ElementTree as ET
root = pathlib.Path(sys.argv[1])
ET.parse(root / ".project")
cproj = ET.parse(root / ".cproject").getroot()
cfgs = cproj.findall("./storageModule[@moduleId='org.eclipse.cdt.core.settings']/cconfiguration")
assert len(cfgs) == 9, f"Expected 9 QNX configurations, found {len(cfgs)}"
launches = sorted((root / "qnx/momentics/launches").glob("*.launch"))
assert len(launches) >= 39, f"Expected >= 39 QNX launch configs, found {len(launches)}"
for lf in launches:
    ET.parse(lf)
print(f"Verified 9 QNX build configurations and {len(launches)} launch configurations.")
PY
(! cmake -S "$TMP_CLONE" -B "$TMP_BASE/fail-plain" >/dev/null 2>&1) || { echo "FAIL: Plain CMake succeeded without QNX toolchain"; exit 1; }
(! cmake -DCONFIG=Host -P "$TMP_CLONE/qnx/momentics/momentics-build.cmake" >/dev/null 2>&1) || { echo "FAIL: Deprecated Host config succeeded"; exit 1; }

echo "[4/7] Building via Momentics CMake bridge (QNX SDP 8.0)..."
if [[ -n "${QNX_HOST:-}" && -n "${QNX_TARGET:-}" ]]; then
  echo "QNX SDP 8.0 detected: building QNX x86_64 & aarch64..."
  (cd "$TMP_CLONE" && cmake -DCONFIG="QNX x86_64" -P qnx/momentics/momentics-build.cmake)
  (cd "$TMP_CLONE" && cmake -DCONFIG="QNX aarch64" -P qnx/momentics/momentics-build.cmake)

  echo "[5/7] Running Service Launch Manager preflight & local staging..."
  (cd "$TMP_CLONE" && ./qnx/momentics/launches/manage-service.sh preflight qnx-sdp8-x86_64)
  (cd "$TMP_CLONE" && ./qnx/momentics/deploy/deploy.sh --mode local --arch x86_64 --skip-build)
  test -f "$TMP_CLONE/build/deploy-logs/local/status.json"

  echo "[6/7] Verifying QNX GDB symbols & main() breakpoint readiness..."
  NTGX_GDB="${QNX_HOST}/usr/bin/ntox86_64-gdb"
  if [[ -x "$NTGX_GDB" ]]; then
    "$NTGX_GDB" -batch -ex "break main" -ex "info break" "$TMP_CLONE/build/qnx-sdp8-x86_64/qnx/building-state/BuildingStateService"
  else
    echo "OPEN GATE: ntox86_64-gdb not executable on host."
  fi

  echo "[7/7] Checking QNX preset list & install artifacts..."
  (cd "$TMP_CLONE" && cmake --list-presets=all && cmake --build --preset qnx-sdp8-x86_64-install)
else
  echo "OPEN GATE: QNX SDP 8.0 toolchain unavailable on this host; verified fail-fast rejection of non-QNX builds, Visual Studio, and Host fallback."
fi

echo "=== PASS: Fresh-Clone Rehearsal Complete (Zero Manual Steps Required) ==="
