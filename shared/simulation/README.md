# `shared/simulation/` (`firevision_simulation`)

Phase 5 software-only, deterministic emergency simulation & scenario engine for **FireVision**.

## Dependency Discipline
- Links **strictly downward** on `shared/units`, `shared/geometry`, `shared/domain`, `shared/{core,logger,time,events,interfaces,serialization,validation,diagnostics,spatial,graph}`, and `shared/sensors` (with zero compile-time or link-time coupling to `shared/digital_twin` rendering types, `Mesh`, `Camera`, `SceneGraph`, `RenderSnapshot`, or `BuildingRenderer`).
- Zero upward dependencies on `qnx/*`, `gateway/*`, `frontend/*`, hardware drivers, ESP32/MQTT/serial/GPIO, or GUI frameworks.
- All outputs carry permanent synthetic provenance (`environment = "SIMULATED"`).
