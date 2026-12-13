# Deployment & Environment Templates (`deploy/`)

**Phase Status:** Phase 9.6 — Containerized Deployment Foundation Complete

## Architecture Overview

- **[docker-compose.yml](../docker-compose.yml):** Unified Compose stack with isolated `firevision_net` bridge network, named volumes (`firevision_gateway_logs`, `firevision_gateway_data`), read-only secret mounting (`/run/secrets/firevision_gateway_secret`), healthchecks (`CONDITION: service_healthy`), and graceful `SIGTERM` / `SIGQUIT` shutdown windows.
- **`dev` Profile (`--profile dev`):** Runs hot-reloading `gateway-dev` (`:8000`) and Vite `frontend-dev` (`:5173`, waits for healthy `gateway-dev`).
- **`prod` Profile (`--profile prod`):** Runs hardened non-root `gateway` (`python:3.11-slim`) behind Nginx `reverse-proxy` (`:8080` serving static Vite production bundle, proxying `/api/*`, `/health`, `/ready`, and WebSocket upgrades `/api/v1/ws/*`).

## Environment & Secrets Rules

- Store only sanitized `*.example` templates in Git (`env/development.env.example`, `env/production.env.example`, `secrets/gateway_secrets.example`).
- **Never commit** real `.env`, `*.secret`, certificates, private keys, or QNX credentials.

## Commands

```bash
# Validate Compose configurations
docker compose --profile dev config --quiet
docker compose --profile prod config --quiet

# Launch Development stack
docker compose --profile dev up --build

# Launch Production stack behind Nginx reverse proxy (:8080)
docker compose --profile prod up -d --build --wait

# Run automated deployment verification
./deploy/scripts/smoke-check.sh
```
