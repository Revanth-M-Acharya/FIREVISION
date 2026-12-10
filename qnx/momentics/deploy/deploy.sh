#!/usr/bin/env bash
set -euo pipefail

# FireVision One-Click 7-Stage Deployment Automation
# Pipeline: Build -> Upload -> Deploy -> Launch -> Attach Debugger -> Collect Logs -> Return Status
# Modes: local | qemu | hardware | network

MODE="local"
CONFIG_NAME=""
ARCH="aarch64"
TARGET_HOST="${QNX_TARGET_HOST:-127.0.0.1}"
QCONN_PORT="${QNX_QCONN_PORT:-8000}"
SSH_TARGET="${QNX_SSH_TARGET:-}"
REMOTE_DIR="${FIREVISION_DEPLOY_DIR:-/tmp/firevision}"
ATTACH_SERVICE=""
VERIFY_SMOKE=0
SKIP_BUILD=0

while [[ $# -gt 0 ]]; do
  case "$1" in
    --mode) MODE="${2:-local}"; shift 2 ;;
    --config) CONFIG_NAME="${2:-}"; shift 2 ;;
    --arch) ARCH="${2:-aarch64}"; shift 2 ;;
    --host) TARGET_HOST="${2:-127.0.0.1}"; shift 2 ;;
    --ssh) SSH_TARGET="${2:-}"; shift 2 ;;
    --attach) ATTACH_SERVICE="${2:-BuildingStateService}"; shift 2 ;;
    --verify-smoke) VERIFY_SMOKE=1; shift ;;
    --skip-build) SKIP_BUILD=1; shift ;;
    *) echo "Unknown argument: $1" >&2; exit 2 ;;
  esac
done

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../.." && pwd)"

if [[ -z "$CONFIG_NAME" ]]; then
  if [[ "$MODE" == "local" ]]; then
    CONFIG_NAME="Host"
  elif [[ "$ARCH" == "x86_64" ]]; then
    CONFIG_NAME="QNX x86_64"
  else
    CONFIG_NAME="QNX aarch64"
  fi
fi

case "$CONFIG_NAME" in
  "Host") BUILD_SUBDIR="host-only-debug" ;;
  "QNX aarch64") BUILD_SUBDIR="qnx-sdp8-aarch64" ;;
  "QNX x86_64") BUILD_SUBDIR="qnx-sdp8-x86_64" ;;
  *)
    SLUG="$(echo "$CONFIG_NAME" | tr '[:upper:]' '[:lower:]')"
    BUILD_SUBDIR="momentics-$SLUG"
    ;;
esac

BUILD_DIR="$REPO_ROOT/build/$BUILD_SUBDIR"
STAGE_DIR="$REPO_ROOT/build/deploy-stage/$MODE"
LOG_DIR="$REPO_ROOT/build/deploy-logs/$MODE"
mkdir -p "$STAGE_DIR" "$LOG_DIR"

DEPLOY_STATUS="PASS"
OPEN_GATES=()

echo "=== FireVision One-Click Deploy [mode=$MODE config='$CONFIG_NAME'] ==="

# 1. BUILD
if [[ "$SKIP_BUILD" -eq 0 ]]; then
  echo "[1/7] Build ($CONFIG_NAME)..."
  cmake -DCONFIG="$CONFIG_NAME" -P "$REPO_ROOT/qnx/momentics/momentics-build.cmake"
else
  echo "[1/7] Build skipped (--skip-build)."
fi

# 2. UPLOAD / STAGE BUNDLE
echo "[2/7] Preparing & uploading bundle..."
SERVICES=(
  "LoggerService:qnx/logger/LoggerService"
  "ConfigurationService:qnx/config-service/ConfigurationService"
  "IPCService:qnx/ipc-service/IPCService"
  "BuildingStateService:qnx/building-state/BuildingStateService"
  "HealthMonitorService:qnx/watchdog/HealthMonitorService"
)

for entry in "${SERVICES[@]}"; do
  NAME="${entry%%:*}"
  REL="${entry#*:}"
  SRC_BIN="$BUILD_DIR/$REL"
  if [[ ! -f "$SRC_BIN" ]]; then
    echo "ERROR: Missing built executable $SRC_BIN" >&2
    exit 1
  fi
  cp "$SRC_BIN" "$STAGE_DIR/$NAME"
  chmod +x "$STAGE_DIR/$NAME"
done
cp "$REPO_ROOT/config/development.conf" "$STAGE_DIR/development.conf"

if [[ "$MODE" != "local" ]]; then
  "$REPO_ROOT/qnx/momentics/targets/check-qconn-target.sh" "$TARGET_HOST" "$QCONN_PORT" || true
  if [[ -n "$SSH_TARGET" ]]; then
    ssh "$SSH_TARGET" "mkdir -p '$REMOTE_DIR'"
    scp -q "$STAGE_DIR"/* "$SSH_TARGET:$REMOTE_DIR/"
    echo "Uploaded bundle via scp to $SSH_TARGET:$REMOTE_DIR"
  else
    OPEN_GATES+=("Remote upload via scp skipped (set QNX_SSH_TARGET=<user@host> or use Momentics qconn AUTO_UPLOAD)")
  fi
fi

# 3. DEPLOY
echo "[3/7] Deploying binaries & configuration..."
if [[ "$MODE" == "local" ]]; then
  LOCAL_DEPLOY="$REPO_ROOT/build/deploy-local"
  mkdir -p "$LOCAL_DEPLOY"
  cp "$STAGE_DIR"/* "$LOCAL_DEPLOY/"
  echo "Staged local deployment bundle in $LOCAL_DEPLOY"
else
  if [[ -n "$SSH_TARGET" ]]; then
    ssh "$SSH_TARGET" "chmod +x '$REMOTE_DIR'/*Service && ls -la '$REMOTE_DIR'" >"$LOG_DIR/deploy-manifest.txt"
  else
    OPEN_GATES+=("Remote deploy permission step awaits QNX_SSH_TARGET or Momentics qconn launch")
  fi
fi

# 4. LAUNCH
echo "[4/7] Launching FireVision services in dependency order..."
if [[ "$MODE" == "local" ]]; then
  # Local non-QNX host build runs deterministic CTest service verification cleanly.
  if [[ "$VERIFY_SMOKE" -eq 1 ]]; then
    ctest --test-dir "$BUILD_DIR" -R "phase1_ipc_and_services_test|phase2_8_end_to_end_integration_test" --output-on-failure | tee "$LOG_DIR/local-service-smoke.log"
  else
    "$LOCAL_DEPLOY/BuildingStateService" "$LOCAL_DEPLOY/development.conf" >"$LOG_DIR/BuildingStateService.log" 2>&1 || true
  fi
elif [[ -n "$SSH_TARGET" ]]; then
  for entry in "${SERVICES[@]}"; do
    NAME="${entry%%:*}"
    ssh "$SSH_TARGET" "slay -f $NAME 2>/dev/null || true; nohup '$REMOTE_DIR/$NAME' '$REMOTE_DIR/development.conf' >'$REMOTE_DIR/${NAME}.log' 2>&1 &"
    sleep 1
  done
  ssh "$SSH_TARGET" "pidin -p LoggerService -p ConfigurationService -p IPCService -p BuildingStateService -p HealthMonitorService" >"$LOG_DIR/remote-pidin.txt" || true
else
  OPEN_GATES+=("Remote service execution awaits QNX_SSH_TARGET or Momentics All_QNX_Services launch")
fi

# 5. ATTACH DEBUGGER
echo "[5/7] Debugger attach check..."
if [[ -n "$ATTACH_SERVICE" && "$MODE" != "local" ]]; then
  if [[ -n "${QNX_HOST:-}" ]]; then
    "$REPO_ROOT/qnx/momentics/debug/auto-attach.sh" "$ATTACH_SERVICE" "$ARCH"
  else
    OPEN_GATES+=("Debugger attach skipped: QNX_HOST unset")
  fi
else
  echo "Debugger attach ready (pass --attach <ServiceName> on QNX targets or use *_Attach.launch)."
fi

# 6. COLLECT LOGS
echo "[6/7] Collecting deployment logs -> $LOG_DIR ..."
if [[ "$MODE" != "local" && -n "$SSH_TARGET" ]]; then
  scp -q "$SSH_TARGET:$REMOTE_DIR/*.log" "$LOG_DIR/" 2>/dev/null || true
fi
ls -1 "$STAGE_DIR" >"$LOG_DIR/staged-artifacts.txt"

# 7. RETURN STATUS
echo "[7/7] Deployment Summary Status:"
cat >"$LOG_DIR/status.json" <<JSON
{
  "mode": "$MODE",
  "config": "$CONFIG_NAME",
  "status": "$DEPLOY_STATUS",
  "stage_dir": "$STAGE_DIR",
  "log_dir": "$LOG_DIR",
  "open_gates_count": ${#OPEN_GATES[@]}
}
JSON
cat "$LOG_DIR/status.json"
for g in "${OPEN_GATES[@]+"${OPEN_GATES[@]}"}"; do
  echo "OPEN GATE: $g"
done
echo "=== FireVision One-Click Deploy Complete ==="
