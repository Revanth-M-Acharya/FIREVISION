#!/usr/bin/env bash
set -euo pipefail

# Convenience helper to launch QNX Momentics IDE (qde) with QNX SDP 8.0
# environment validated and a clean external workspace pointed at this repo.
#
# Usage:
#   source <QNX_SDP_8_0>/qnxsdp-env.sh
#   ./qnx/momentics/open-momentics.sh [workspace_dir]

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
WORKSPACE_DIR="${1:-${HOME}/firevision-momentics-workspace}"

if [[ -z "${QNX_HOST:-}" || -z "${QNX_TARGET:-}" ]]; then
  echo "ERROR: QNX_HOST and QNX_TARGET must be set." >&2
  echo "Run: source <QNX_SDP_8_0>/qnxsdp-env.sh" >&2
  exit 1
fi

QDE_BIN="$(command -v qde || true)"
if [[ -z "$QDE_BIN" && -x "${QNX_HOST}/usr/bin/qde" ]]; then
  QDE_BIN="${QNX_HOST}/usr/bin/qde"
fi
if [[ -z "$QDE_BIN" ]]; then
  echo "ERROR: Could not locate QNX Momentics IDE ('qde') on PATH or in ${QNX_HOST}/usr/bin." >&2
  exit 1
fi

mkdir -p "$WORKSPACE_DIR"
if [[ ! -f "$WORKSPACE_DIR/.metadata/.plugins/org.eclipse.ui.workbench/workingsets.xml" ]]; then
  "$SCRIPT_DIR/workspace/bootstrap-workspace.sh" "$WORKSPACE_DIR"
fi
echo "Launching QNX Momentics IDE:"
echo "  Repository : $REPO_ROOT"
echo "  Workspace  : $WORKSPACE_DIR"
echo "  QNX_HOST   : $QNX_HOST"
echo "  QNX_TARGET : $QNX_TARGET"

exec "$QDE_BIN" -data "$WORKSPACE_DIR" -import "$REPO_ROOT"
