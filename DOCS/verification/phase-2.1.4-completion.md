# Phase 2.1.4 — Infrastructure Completion Report

## Objective
Model static building circulation and access infrastructure (corridors, doors, windows, staircases, elevators, exits).

## Scope
`CorridorModel`, `DoorModel`, `WindowModel`, `StaircaseModel`, `ElevatorModel`, `ExitModel`, `SpaceRef`, `InfrastructureCollection`, `InfrastructureValidator`, and `InfrastructureSerializer` under `qnx/building-state/`.

## Out of scope
Open/closed or available status, elevator operation, evacuation route choice, dispatch, sensor state, and hazard effects.

## Implementation tasks
- Defined static infrastructure models and `SpaceRef` in `qnx/building-state/include/firevision/building_state/infrastructure_model.hpp` reusing `domain::ids::TypedId` and existing `geometry`/`units` types.
- Implemented cross-reference/geometry/bounds validation (`InfrastructureValidator`) and binary serialization (`InfrastructureSerializer`) in `qnx/building-state/src/infrastructure_model.cpp`.

## Expected deliverables
- Static infrastructure models, validator, and versioned serializer (`qnx/building-state/`).
- Focused unit tests (`tests/unit/phase2_1_4_infrastructure_test.cpp`).
- Architecture and traceability documentation (`DOCS/architecture/phase-2.1.4-infrastructure.md`).

## Development checklist
- Separated static construction attributes from Phase 2.2 dynamic state.
- Reused `domain::ids::TypedId` without modifying frozen `shared/domain/` or introducing new graph abstractions.
- Bounded collection sizes (`kMaxInfraItemsPerFamily`, `kMaxConnectedRefs`).

## Testing checklist
- All 6 entity families validated end-to-end.
- Dangling `RoomId`/`FloorId`, door self-loops, `< 2` or duplicate floors on stairs/elevators, duplicate IDs, degenerate corridor segments, non-positive widths, and `NaN` positions rejected.
- Serialization round-trip and malformed data rejection.

## Verification checklist
- `./tools/verify-phase0.sh`: Passed on macOS host (`AppleClang 21.0.0`, `cmake`), including `10/10` CTest suites and dependency isolation.
- QNX SDP 8.0 target build (`qnx-sdp8-aarch64`): **OPEN GATE (NOT RUN)** — QNX SDP 8.0 toolchain unavailable on this macOS host.

## Documentation updates required
- Added `DOCS/architecture/phase-2.1.4-infrastructure.md` and `DOCS/verification/phase-2.1.4-completion.md`.

## Success criteria
Static circulation and access infrastructure is represented consistently and validates without implementing dynamic behavior or routing.

## Git commit policy
Committed on `phase-2.1.4/infrastructure` only after all local build, test, dependency, link, and hygiene gates passed. Not pushed to remote.
