# Phase 2.6 — Building Queries Completion Report

## Objective
Provide bounded, deterministic, read-only query APIs for consumers of the Building State Model.

## Scope
`QueryOptions`, `QueryResultItem<T>`, `BoundedQueryList<T>`, `AdjacentSpaceInfo`, and `BuildingQueryEngine` under `qnx/building-state/`.

## Out of scope
Route planning, risk assessment, mission recommendations, unbounded ad hoc query language, and direct mutation through query APIs.

## Implementation tasks
- Implemented single-ID lookups, containment/relationship lists, topological adjacency over `BuildingGraph`, and `geometry::BoundingBox` spatial queries in `qnx/building-state/include/firevision/building_state/building_queries.hpp` and `src/building_queries.cpp`.

## Expected deliverables
- Read-only `BuildingQueryEngine`, bounded result envelopes, unit tests, and architecture/completion docs.

## Development checklist
- Strictly read-only (`const` references to `StaticBuildingDigitalModel` and `WorldStateSnapshot`).
- Bounded `max_results` in `[1, 4096]`, deterministic ID ordering, and explicit snapshot version/degraded metadata.

## Testing checklist
- Lookup success and `NotFound` failure; stale `expected_min_bsm_version` rejection; `max_results == 0` / `> 4096` rejection.
- Deterministic ID ordering on unsorted rooms/sensors; bounded `max_results` truncation; empty result handling; `BuildingGraph` adjacency; `BoundingBox` spatial filtering.

## Verification checklist
- `./tools/verify-phase0.sh`: Passed on macOS host (`AppleClang 21.0.0`, `cmake`), including `19/19` CTest suites and dependency isolation.
- QNX SDP 8.0 target build (`qnx-sdp8-aarch64`): **OPEN GATE (NOT RUN)** — QNX SDP 8.0 toolchain unavailable on this macOS host.

## Documentation updates required
- Added `DOCS/architecture/phase-2.6-building-queries.md` and `DOCS/verification/phase-2.6-completion.md`.

## Success criteria
Consumers can read consistent building state through documented, bounded, deterministic, testable contracts.

## Git commit policy
Committed on `phase-2.6/building-queries` only after all local build, test, dependency, link, and hygiene gates passed. Not pushed to remote.
