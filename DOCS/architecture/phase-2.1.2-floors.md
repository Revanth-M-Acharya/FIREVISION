# Phase 2.1.2 — Floors Specification

**Module:** `qnx/building-state/` (`firevision::building_state::FloorModel`, `FloorCollection`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (`Building → Floor`, floor elevations, immutable map geometry)

## 1. Floor Identity, Ordering, and Elevation Semantics

- **Non-numeric labels:** `label` (`<= 32` bytes) supports `"B1"`, `"G"`, `"M"`, `"2"`, etc. Ordering never relies on string parsing of `label`.
- **Deterministic order:** `order_index` (`std::int32_t`) defines vertical order (`... < -1 < 0 < 1 < ...`); `FloorCollection::sort_deterministic()` sorts by `(order_index, id)`.
- **Elevation & Height:** `elevation` and `height` use `units::Distance` (meters); `elevation` must be finite and `height > 0`.
- **Geometry:** `footprint` uses `geometry::Rectangle` in the floor's local 2D frame with finite origin and strictly positive `width` and `height`; `local_origin()` returns `geometry::FloorCoordinate`.

## 2. Invariants & Validation (`FloorCollectionValidator`)

- `FloorCollection::building_id` must be valid, with `1..256` floors.
- Every `FloorId` must be valid and unique; every `order_index` must be unique.
- Every floor's `building_id` must match `FloorCollection::building_id`.
- `FloorKind` must not be `Unspecified`.

## 3. Serialization Contract (`FloorCollectionSerializer`)

- Wire header: magic `0x4656464C` (`"FVFL"`) + `ContractVersion{1, 0, 0}`.
- Rejects truncated buffers, wrong magic, unsupported major versions, oversized labels, invalid `FloorKind`, or floor count `> 256`.
