# Phase 2.1.5 — Zones Specification

**Module:** `qnx/building-state/` (`firevision::building_state::ZoneModel`, `ZoneCollection`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (`Floor → Zone` organization, static zone boundaries)

## 1. Static Zone Semantics vs. Environmental Zones (Phase 2.4)

- `ZoneModel` defines **static organizational/architectural regions** (`FireCompartment`, `SmokeCompartment`, `RefugeArea`, `StagingArea`, `OperationalSector`, `General`).
- It contains **no** live hazard levels, risk scores, occupancy aggregates, alerts, or sensor fusion output (those belong to Phases 2.2–2.4).
- **Overlapping zones** on the same floor are explicitly permitted (e.g., an `OperationalSector` or `StagingArea` overlapping a `FireCompartment`).
- **Membership & Geometry:** A zone must specify either a valid floor-contained `geometry::Polygon` (3..128 finite vertices, positive area) or valid member rooms/corridors on the same `floor_id` (or both).

## 2. Serialization Contract (`ZoneCollectionSerializer`)

- Wire header: magic `0x46565A4E` (`"FVZN"`) + `ContractVersion{1, 0, 0}`.
- Enforces bounded collection/member limits (`kMaxZonesPerCollection = 2048`, `kMaxZoneMembers = 512`).
