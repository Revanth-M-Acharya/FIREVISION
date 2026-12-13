# API & Presentation Gateway (`gateway/`)

**Owner:** Integration & Platform Engineering  
**Stack:** Python 3.11+ · FastAPI 0.119 · Pydantic v2 · Uvicorn  
**Phase Status:** Phase 9.8 — Monitoring, Metrics, Timing & Health Dashboard Backend Complete

## Architectural Boundary

Per [06-overall-system-architecture.md](../DOCS/06-overall-system-architecture.md):

- The gateway is a **non-safety-critical** HTTP/WebSocket integration bridge connecting client applications (`frontend/`) with backend telemetry/simulation services.
- **No command authority:** The gateway must never own safety-critical QNX mission state or bypass core C++ validation engines.

## Directory Structure (Phase 9.1)

- `app/main.py`: `create_app()` FastAPI factory, CORS, correlation ID middleware, and ASGI entrypoint.
- `app/core/`: `config.py` (`FIREVISION_*` env loader), `logging.py` (JSON/console logging + `request_id`), `metadata.py`, `errors.py` (standardized `ErrorEnvelope`), and `lifecycle.py` (lifespan manager).
- `app/dependencies/`: FastAPI `Depends(...)` providers backed by `app.state`.
- `app/schemas/`: Pydantic v2 response and error envelope contracts.
- `app/services/`: `ServiceRegistry` (`ManagedService` protocol) and `HealthService`.
- `app/api/`: Versioned routing (`/api/v1`) and root probes (`/health`, `/ready`, `/version`, `/metadata`).

## API Resource Groups (`/api/v1`)

- **System & Probes:** `/health`, `/ready`, `/version`, `/metadata`, `/api/v1/system/status`, `/api/v1/statistics`, `/api/v1/metrics`
- **Facility:** `/api/v1/facility`, `/floors`, `/rooms`, `/zones`, `/staircases`, `/elevators`, `/exits`
- **Snapshots & Replay:** `/api/v1/snapshot/latest`, `/api/v1/snapshots`, `/api/v1/snapshots/{tick}`, `/api/v1/replay`, `/api/v1/replay/control`, `/api/v1/replay/bookmarks`
- **Domain Telemetry & Controls:** `/api/v1/sensors`, `/api/v1/fire`, `/api/v1/victims`, `/api/v1/robots`, `/api/v1/firefighters`, `/api/v1/camera`, `/api/v1/timeline`, `/api/v1/simulation`, `/api/v1/configuration`
- **Real-Time Streaming:** `WS /api/v1/ws/stream`, `WS /api/v1/ws/topics/{topic}`, `GET /api/v1/stream/topics`, `GET /api/v1/stream/metrics`
- **Synchronization:** `GET /api/v1/sync/status`, `/version`, `/delta`, `/clock`, `/validate`, `POST /api/v1/sync/reconcile` (`sync_delta` WS frames)
- **QNX Gateway:** `GET /api/v1/qnx/status`, `/logs`, `POST /api/v1/qnx/mode` (`mock` / `real`), `/ingest`, `/publish`, `/mock/simulate`, `/poll-once`
- **Configuration Management:** `GET/PATCH /api/v1/configuration`, `/full`, `/features`, `POST /reload`, `POST /profile/{profile}` (`gateway/config/` YAML/JSON + `FIREVISION_*` env)
- **Monitoring & Diagnostics:** `GET /api/v1/monitoring/dashboard`, `/counters`, `/resources`, `/diagnostics`, `/logs`, `POST /api/v1/monitoring/fps`

## Running Locally

```bash
cd gateway
.venv/bin/uvicorn app.main:app --host 127.0.0.1 --port 8000 --reload
```

## Verification Commands

```bash
cd gateway
.venv/bin/ruff check app tests
.venv/bin/ruff format --check app tests
.venv/bin/mypy app tests
.venv/bin/pytest
```
