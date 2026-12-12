# `shared/simulation/` (`firevision_simulation`)

Phase 5 software-only, deterministic emergency simulation & scenario engine for **FireVision**.

## Dependency Discipline
- Depends **strictly downward** on `shared/units`, `shared/geometry`, `shared/domain`, `shared/{core,logger,time,events,interfaces,serialization,validation,diagnostics,spatial,graph}`, `shared/sensors`, and `shared/digital_twin`.
- Zero upward dependencies on `qnx/*`, `gateway/*`, `frontend/*`, hardware drivers, or GUI frameworks.
- All outputs carry permanent synthetic provenance (`environment = "SIMULATED"`).
