# Phase 2.1.3 — Rooms Specification

**Module:** `qnx/building-state/` (`firevision::building_state::RoomModel`, `RoomCollection`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (`Floor → Room` containment)

## 1. Room Schema and Geometry Semantics

- **Identity & Membership:** `id` (`domain::ids::RoomId`), `floor_id` (`domain::ids::FloorId`), optional `zone_id` (`domain::ids::ZoneId`, `0` if unassigned before Phase 2.1.5).
- **Non-rectangular Geometry:** `boundary` uses `geometry::Polygon` in the parent floor's 2D coordinate frame (`geometry::FloorCoordinate` / `local_origin()`). Supports arbitrary simple polygons (3..128 finite vertices) with positive shoelace area (`compute_area()` -> `units::Area`).
- **Static Attributes:** `label` (`1..64` bytes), `type` (`RoomType`), optional `ceiling_height` (`units::Distance >= 0`). No dynamic occupancy, sensor, or hazard state.

## 2. Containment & Invariants (`RoomCollectionValidator`)

- Unique valid `RoomId`s and valid `FloorId`s.
- When a `FloorCollection` is supplied, verifies `building_id` match, that every `RoomModel::floor_id` exists, and that every polygon vertex lies inside the parent floor's `footprint` rectangle.

## 3. Serialization Contract (`RoomCollectionSerializer`)

- Wire header: magic `0x4656524D` (`"FVRM"`) + `ContractVersion{1, 0, 0}`.
- Rejects truncated buffers, wrong magic, unsupported major versions, invalid `RoomType`, or polygon vertex count `> 128`.
