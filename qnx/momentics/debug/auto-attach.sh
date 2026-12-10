#!/usr/bin/env bash
set -euo pipefail

# Portable QNX Remote Automatic Attach Debugger Helper
# Discovers or accepts a remote PID on a QNX target and attaches nto*-gdb
# with FireVision source lookup, sysroot, solib paths, and pretty-printers.
#
# Usage:
#   source <QNX_SDP_8_0>/qnxsdp-env.sh
#   ./qnx/momentics/debug/auto-attach.sh <ServiceBinaryName> [aarch64|x86_64] [pid]

SERVICE_NAME="${1:-BuildingStateService}"
ARCH="${2:-aarch64}"
PID_OVERRIDE="${3:-}"
TARGET_HOST="${QNX_TARGET_HOST:-127.0.0.1}"
QCONN_PORT="${QNX_QCONN_PORT:-8000}"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../.." && pwd)"

if [[ "$ARCH" == "x86_64" ]]; then
  GDB_BIN="${QNX_HOST:-}/usr/bin/ntox86_64-gdb"
  SOLIB_SYSROOT="${QNX_TARGET:-}/x86_64"
  BIN_PATH="$(find "$REPO_ROOT/build/qnx-sdp8-x86_64/qnx" -type f -name "$SERVICE_NAME" 2>/dev/null | head -n1 || true)"
else
  GDB_BIN="${QNX_HOST:-}/usr/bin/ntoaarch64-gdb"
  SOLIB_SYSROOT="${QNX_TARGET:-}/aarch64le"
  BIN_PATH="$(find "$REPO_ROOT/build/qnx-sdp8-aarch64/qnx" -type f -name "$SERVICE_NAME" 2>/dev/null | head -n1 || true)"
fi

if [[ -z "${QNX_HOST:-}" || ! -x "$GDB_BIN" ]]; then
  echo "ERROR: QNX GDB binary not found ($GDB_BIN). Source qnxsdp-env.sh first." >&2
  exit 1
fi

if [[ -z "$BIN_PATH" || ! -f "$BIN_PATH" ]]; then
  echo "ERROR: Built ELF binary for '$SERVICE_NAME' ($ARCH) not found under build/." >&2
  exit 1
fi

echo "Launching QNX GDB attach session for $SERVICE_NAME on ${TARGET_HOST}:${QCONN_PORT}..."
exec "$GDB_BIN" \
  -q \
  -x "$REPO_ROOT/qnx/momentics/debug/qnx-gdbinit" \
  -ex "set sysroot $SOLIB_SYSROOT" \
  -ex "set solib-search-path $SOLIB_SYSROOT/lib:$SOLIB_SYSROOT/usr/lib:$SOLIB_SYSROOT/lib/dll" \
  -ex "target qnx ${TARGET_HOST}:${QCONN_PORT}" \
  ${PID_OVERRIDE:+-ex "attach ${PID_OVERRIDE}"} \
  "$BIN_PATH"
