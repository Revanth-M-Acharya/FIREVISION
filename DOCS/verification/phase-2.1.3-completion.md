# Phase 2.1.3 — Rooms Completion Report

## Objective
Represent static rooms/spaces and their geometric containment within floors.

## Scope
`RoomModel`, `RoomType`, `RoomCollection`, `RoomCollectionValidator`, and `RoomCollectionSerializer` under `qnx/building-state/`.

## Out of scope
Occupancy, personnel, sensor observations, hazards, dynamic room conditions, and route planning.

## Implementation tasks
- Defined `RoomModel` and `RoomCollection` in `qnx/building-state/include/firevision/building_state/room_model.hpp`.
- Implemented shoelace polygon area calculation, floor containment checks, `RoomCollectionValidator`, and `RoomCollectionSerializer` in `qnx/building-state/src/room_model.cpp`.

## Expected deliverables
- Room model, floor association, validator, and versioned serializer (`qnx/building-state/`).
- Focused unit tests (`tests/unit/phase2_1_3_rooms_test.cpp`).
- Architecture and traceability documentation (`DOCS/architecture/phase-2.1.3-rooms.md`).

## Development checklist
- Supports rectangular and non-rectangular polygons via `geometry::Polygon`.
- Uses `domain::ids::RoomId`, `domain::ids::FloorId`, `units::Area`, and `units::Distance`.
- No dynamic state embedded in static room records.

## Testing checklist
- Rectangular and non-rectangular (`L`-shaped) polygon area and containment validation.
- Boundary vertex on floor edge passes; vertex outside floor footprint fails.
- Rejects `< 3` vertices, collinear zero-area polygon, `NaN` vertex, unknown `FloorId`, and duplicate `RoomId`.
- Serialization round-trip and malformed input rejection.

## Verification checklist
- `./tools/verify-phase0.sh`: Passed on macOS host (`AppleClang 21.0.0`, `cmake`), including `9/9` CTest suites and dependency isolation.
- QNX SDP 8.0 target build (`qnx-sdp8-aarch64`): **OPEN GATE (NOT RUN)** — QNX SDP 8.0 toolchain unavailable on this macOS host.

## Documentation updates required
- Added `DOCS/architecture/phase-2.1.3-rooms.md` and `DOCS/verification/phase-2.1.3-completion.md`.

## Success criteria
Rooms map to their intended floor, polygon geometry is validated for containment and area, and all tests and gates pass.

## Git commit policy
Committed on `phase-2.1.3/rooms` only after all local build, test, dependency, link, and hygiene gates passed. Not pushed to remote.
