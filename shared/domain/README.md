# Canonical Domain Layer (`shared/domain/`)

Canonical location of all FireVision business entities and strongly typed IDs (`shared/domain/include/firevision/domain/ids/`).

## Dependency Rule

`shared/domain/` is the innermost layer:
- **Zero dependencies** on `qnx/` services, `gateway/`, `frontend/`, `simulation/`, `shared/interfaces/`, `shared/events/`, or `shared/ipc/`.
- Contains **data representation only** (no business logic, no algorithms, no I/O).
