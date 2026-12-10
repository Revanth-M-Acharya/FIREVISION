#!/usr/bin/env bash
set -euo pipefail

# Portable QNX Target Navigator qconn preflight check (non-destructive).
# Checks TCP reachability to qconn (default 127.0.0.1:8000 or $QNX_TARGET_HOST).

TARGET_HOST="${1:-${QNX_TARGET_HOST:-127.0.0.1}}"
QCONN_PORT="${2:-${QNX_QCONN_PORT:-8000}}"

echo "Checking QNX Target Navigator qconn endpoint: ${TARGET_HOST}:${QCONN_PORT}"
python3 - "$TARGET_HOST" "$QCONN_PORT" <<'PY'
import socket, sys
host, port = sys.argv[1], int(sys.argv[2])
sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
sock.settimeout(2.0)
try:
    sock.connect((host, port))
    print(f"PASS: qconn reachable at {host}:{port}")
except OSError as exc:
    print(f"OPEN GATE (target unreachable): qconn not reachable at {host}:{port} ({exc})")
    sys.exit(2)
finally:
    sock.close()
PY
