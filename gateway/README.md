# API & Presentation Gateway (`gateway/`)

**Owner:** Integration & Platform Engineering  
**Stack:** Python 3.11+ · FastAPI 0.119 · Pydantic v2 · Uvicorn  
**Phase Status:** Phase 9.1 — FastAPI Backend Foundation Complete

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
