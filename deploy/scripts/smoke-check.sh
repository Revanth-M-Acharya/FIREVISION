#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT_DIR"

echo "=== FireVision Phase 9.6 Deployment Verification ==="

echo "[1/3] Validating Docker Compose development & production profiles..."
docker compose --profile dev config --quiet
docker compose --profile prod config --quiet
echo "PASS: Compose dev & prod configs validated."

if ! docker info >/dev/null 2>&1; then
  echo "SKIP: Docker daemon is not running on this host; skipping container build/startup/shutdown."
  exit 0
fi

echo "[2/3] Building & starting production containers (gateway -> reverse-proxy)..."
cleanup() {
  docker compose --profile prod down --remove-orphans >/dev/null 2>&1 || true
}
trap cleanup EXIT

docker compose --profile prod up -d --build --wait
echo "PASS: Production containers built and became healthy in startup order."

echo "[3/3] Probing reverse-proxy service communication & graceful shutdown..."
curl --noproxy '*' -fsS http://127.0.0.1:8080/nginx-health
curl --noproxy '*' -fsS http://127.0.0.1:8080/api/v1/system/status >/dev/null
curl --noproxy '*' -fsS http://127.0.0.1:8080/api/v1/sync/validate >/dev/null
docker compose --profile prod down --timeout 15
echo "PASS: Container build, startup ordering, proxy communication, and graceful shutdown verified."
