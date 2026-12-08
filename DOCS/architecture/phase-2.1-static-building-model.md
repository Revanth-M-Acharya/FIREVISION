# Phase 2.1 — Static Building Digital Model Overview

**Status:** Phases 2.1.1–2.1.8 Complete (Static Model Only — Synthetic/Non-Operational)  
**Module:** `qnx/building-state/` (`firevision_building_state_lib`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md), [12-data-models.md](../12-data-models.md)

## 1. Integrated Components

1. [phase-2.1.1-building-identity.md](phase-2.1.1-building-identity.md): `BuildingIdentity`
2. [phase-2.1.2-floors.md](phase-2.1.2-floors.md): `FloorModel`, `FloorCollection`
3. [phase-2.1.3-rooms.md](phase-2.1.3-rooms.md): `RoomModel`, `RoomCollection`
4. [phase-2.1.4-infrastructure.md](phase-2.1.4-infrastructure.md): `CorridorModel`, `DoorModel`, `WindowModel`, `StaircaseModel`, `ElevatorModel`, `ExitModel`
5. [phase-2.1.5-zones.md](phase-2.1.5-zones.md): `ZoneModel`, `ZoneCollection`
6. [phase-2.1.6-building-graph.md](phase-2.1.6-building-graph.md): `BuildingGraph`, `BuildingGraphBuilder`
7. [phase-2.1.7-validation.md](phase-2.1.7-validation.md): `StaticBuildingValidator`, `StaticValidationReport`
8. Integration (`static_building_digital_model.hpp`): `StaticBuildingDigitalModel`, `StaticBuildingDigitalModelFactory`, `StaticBuildingDigitalModelSerializer`, and `BuildingStateService::load_static_model()`.

## 2. Build & Test Instructions

- Host-only verification: `./tools/verify-phase0.sh`
- QNX SDP 8.0 target build: `source <QNX_SDP_8_0>/qnxsdp-env.sh && cmake --preset qnx-sdp8-aarch64 && cmake --build --preset qnx-sdp8-aarch64`

## 3. Known Limitations

- Models static topology and metadata only (`to_domain_building_state()` marks dynamic passability `false` so static structure never implies live safety).
- QNX SDP 8.0 target compilation and Neutrino runtime verification remain an open gate until run on a QNX SDP 8.0 host.
