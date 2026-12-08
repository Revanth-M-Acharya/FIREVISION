# Phase 2.1.2 — Floors Completion Report

## Objective
Model ordered floors belonging to a building, with explicit identity, elevation, and geometry association.

## Scope
`FloorModel`, `FloorKind`, `FloorCollection`, `FloorCollectionValidator`, and `FloorCollectionSerializer` under `qnx/building-state/`.

## Out of scope
Rooms, infrastructure connectivity, dynamic accessibility, occupants, sensors, hazards, and routing algorithms.

## Implementation tasks
- Defined `FloorModel` and `FloorCollection` in `qnx/building-state/include/firevision/building_state/floor_model.hpp`.
- Implemented `FloorCollectionValidator` and `FloorCollectionSerializer` in `qnx/building-state/src/floor_model.cpp`, sharing `binary_codec_helpers.hpp` with `building_identity.cpp`.

## Expected deliverables
- Floor model, building association, validator, and versioned serializer (`qnx/building-state/`).
- Focused unit tests (`tests/unit/phase2_1_2_floors_test.cpp`).
- Architecture and traceability documentation (`DOCS/architecture/phase-2.1.2-floors.md`).

## Development checklist
- Supports basement/ground/mezzanine ordering via `order_index` without assuming numeric labels.
- Uses `units::Distance`, `geometry::Rectangle`, `geometry::FloorCoordinate`, and `domain::ids::FloorId`.
- Zero duplicated binary codec helpers.

## Testing checklist
- Deterministic ordering and non-numeric labels (`"B1"`, `"G"`, `"M"`).
- Building membership mismatch rejection.
- Duplicate `FloorId` and duplicate `order_index` rejection.
- Invalid `NaN` elevation, non-positive height, and invalid footprint rejection.
- Serialization round-trip and malformed input rejection.

## Verification checklist
- `./tools/verify-phase0.sh`: Passed on macOS host (`AppleClang 21.0.0`, `cmake`), including `8/8` CTest suites and dependency isolation.
- QNX SDP 8.0 target build (`qnx-sdp8-aarch64`): **OPEN GATE (NOT RUN)** — QNX SDP 8.0 toolchain unavailable on this macOS host.

## Documentation updates required
- Added `DOCS/architecture/phase-2.1.2-floors.md` and `DOCS/verification/phase-2.1.2-completion.md`.

## Success criteria
Floors are deterministically ordered, correctly associated with `BuildingId`, validatable, serializable, and covered by passing tests.

## Git commit policy
Committed on `phase-2.1.2/floors` only after all local build, test, dependency, link, and hygiene gates passed. Not pushed to remote.
