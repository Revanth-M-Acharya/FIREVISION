#!/usr/bin/env bash
set -euo pipefail

# FireVision Momentics Launch Manager Helper
# Provides dependency ordering awareness, preflight failure detection,
# Mission Core Phase-3 readiness check, and target service restart workflows.
#
# Usage:
#   ./qnx/momentics/launches/manage-service.sh preflight [preset]
#   ./qnx/momentics/launches/manage-service.sh check-mission-core [preset]
#   ./qnx/momentics/launches/manage-service.sh restart <ServiceName> [preset]
#   ./qnx/momentics/launches/manage-service.sh run-single <ServiceName> [preset]

CMD="${1:-preflight}"
ARG2="${2:-qnx-sdp8-aarch64}"
ARG3="${3:-qnx-sdp8-aarch64}"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../.." && pwd)"

service_rel_path() {
  case "$1" in
    LoggerService) echo "qnx/logger/LoggerService" ;;
    ConfigurationService) echo "qnx/config-service/ConfigurationService" ;;
    IPCService) echo "qnx/ipc-service/IPCService" ;;
    BuildingStateService) echo "qnx/building-state/BuildingStateService" ;;
    HealthMonitorService) echo "qnx/watchdog/HealthMonitorService" ;;
    *) return 1 ;;
  esac
}

case "$CMD" in
  preflight)
    PRESET="$ARG2"
    BDIR="$REPO_ROOT/build/$PRESET"
    MISSING=0
    for svc in LoggerService ConfigurationService IPCService BuildingStateService HealthMonitorService; do
      REL="$(service_rel_path "$svc")"
      if [[ ! -f "$BDIR/$REL" ]]; then
        echo "FAILURE_DETECTED: Missing built binary $BDIR/$REL (build preset '$PRESET' first)" >&2
        MISSING=$((MISSING + 1))
      fi
    done
    if [[ ! -f "$REPO_ROOT/config/development.conf" ]]; then
      echo "FAILURE_DETECTED: Missing required runtime config config/development.conf" >&2
      exit 1
    fi
    if [[ "$MISSING" -gt 0 ]]; then
      exit 1
    fi
    if [[ -x "$REPO_ROOT/qnx/momentics/targets/check-qconn-target.sh" ]]; then
      "$REPO_ROOT/qnx/momentics/targets/check-qconn-target.sh" "${QNX_TARGET_HOST:-127.0.0.1}" "${QNX_QCONN_PORT:-8000}" || true
    fi
    echo "PREFLIGHT_OK: All 5 QNX services and config verified in $BDIR"
    ;;

  check-mission-core)
    PRESET="$ARG2"
    BDIR="$REPO_ROOT/build/$PRESET"
    if [[ -x "$BDIR/qnx/mission-core/MissionCoreService" ]]; then
      echo "MISSION_CORE_READY: $BDIR/qnx/mission-core/MissionCoreService"
    else
      echo "MISSION_CORE_PLACEHOLDER: qnx/mission-core/ is reserved for Phase 3 (upstream Logger/Config/IPC/BSM/Watchdog active)."
    fi
    ;;

  run-single)
    SERVICE="$ARG2"
    PRESET="$ARG3"
    REL="$(service_rel_path "$SERVICE")" || {
      echo "FAILURE_DETECTED: Unknown FireVision service '$SERVICE'" >&2
      exit 1
    }
    BIN="$REPO_ROOT/build/$PRESET/$REL"
    if [[ ! -x "$BIN" ]]; then
      echo "FAILURE_DETECTED: Executable '$BIN' missing or not built for preset '$PRESET'." >&2
      exit 1
    fi
    echo "Service binary verified ($BIN); launch via Momentics '$SERVICE' target configuration."
    ;;

  restart)
    SERVICE="$ARG2"
    PRESET="$ARG3"
    REL="$(service_rel_path "$SERVICE")" || {
      echo "FAILURE_DETECTED: Unknown FireVision service '$SERVICE'" >&2
      exit 1
    }
    TARGET_HOST="${QNX_TARGET_HOST:-127.0.0.1}"
    echo "Restarting '$SERVICE' ($PRESET) on QNX target ${TARGET_HOST}..."
    if command -v ssh >/dev/null 2>&1 && [[ -n "${QNX_SSH_TARGET:-}" ]]; then
      ssh "${QNX_SSH_TARGET}" "slay -f $SERVICE 2>/dev/null || true; sleep 1; nohup /tmp/firevision/$SERVICE /tmp/firevision/development.conf >/tmp/firevision/${SERVICE}.log 2>&1 &"
      sleep 1
      ssh "${QNX_SSH_TARGET}" "pidin -p $SERVICE"
      echo "RESTART_OK: $SERVICE active on $QNX_SSH_TARGET"
    else
      echo "RESTART_READY: Set QNX_SSH_TARGET=<user@host> for unattended SSH slay/relaunch, or click Relaunch in Momentics Debug view for $REL."
    fi
    ;;

  *)
    echo "FAILURE_DETECTED: Unknown command '$CMD'" >&2
    exit 1
    ;;
esac
