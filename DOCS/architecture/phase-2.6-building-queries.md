# Phase 2.6 — Building Queries Specification

**Module:** `qnx/building-state/` (`firevision::building_state::BuildingQueryEngine`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (Immutable snapshots, version consistency), [shared/spatial](../../shared/spatial/include/firevision/spatial/spatial.hpp)

## 1. Query Semantics & Bounds

- `BuildingQueryEngine` is strictly **read-only** over an immutable `(StaticBuildingDigitalModel, WorldStateSnapshot)` pair.
- Every returned `QueryResultItem<T>` and `BoundedQueryList<T>` carries `bsm_version`, `map_revision`, and `snapshot_degraded`.
- `QueryOptions` enforces `max_results` in `[1, 4096]` (`kDefaultMaxQueryResults = 256`, `kMaxQueryResultLimit = 4096`) and rejects stale snapshots when `expected_min_bsm_version > snapshot.bsm_version`.
- All list outputs are deterministically sorted by entity ID and set `truncated = true` with `total_matches` when results exceed `max_results`.

## 2. Out of Scope

Contains no route planning, shortest-path search, risk scoring, mission recommendations, or state mutation.
