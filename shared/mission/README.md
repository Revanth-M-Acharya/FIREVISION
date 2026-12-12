# `shared/mission/` (`firevision_mission`)

Phase 6 software-only Tactical Mission Engine for **FireVision**.

## Architectural Discipline
- Consumes strictly immutable `MissionInputSnapshot` views from Phases 2–5 and publishes immutable `MissionSnapshot` updates.
- Links **strictly downward** on `shared/{units,geometry,domain,core,logger,time,events,interfaces,serialization,validation,diagnostics,spatial,graph}`, `shared/sensors`, `shared/digital_twin`, and `shared/simulation`.
- Zero reverse dependencies on `qnx/*`, `gateway/*`, `frontend/*`.
- Zero hardware, physical sensor, camera, MQTT, ESP32, GPIO, serial, networking, or UI framework dependencies.
