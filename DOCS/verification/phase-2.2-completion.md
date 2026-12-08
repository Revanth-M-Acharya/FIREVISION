# Phase 2.2 — Dynamic Building State Completion Report

## Objective
Represent time-varying state associated with building entities, occupants, firefighters, and commanders while preserving time, provenance, and uncertainty.

## Scope
`DynamicObservationMeta`, `EpistemicLabel`, `DoorDynamicState`, `ElevatorDynamicState`, `StairDynamicState`, `ExitDynamicState`, `OccupantDynamicState`, `FirefighterDynamicState`, `CommanderDynamicState`, `DynamicBuildingStateSnapshot`, `DynamicBuildingStateTracker`, `DynamicBuildingStateValidator`, and `DynamicBuildingStateSerializer` under `qnx/building-state/`.

## Out of scope
Mission lifecycle ownership, dispatch, autonomous personnel tracking claims, AI inference, sensor fusion algorithms, and persistence service.

## Implementation tasks
- Implemented dynamic entity models, thread-safe bounded tracker, staleness/conflict handling, and binary serialization (`0x46564459` `"FVDY"`, `ContractVersion{1, 0, 0}`) in `qnx/building-state/include/firevision/building_state/dynamic_building_state.hpp` and `src/dynamic_building_state.cpp`.

## Expected deliverables
- Dynamic state models, tracker, validator, serializer, unit tests, and architecture/completion docs.

## Development checklist
- Distinguishes `Unknown`, `Known`, `Inferred`, `Conflicting`, `Stale`, `Invalid`, and `Simulated`.
- Enforces monotonic `event_time` updates, bounded history (`kMaxDynamicHistoryEntries = 1024`), and immutable value snapshots.
- No MOC mission lifecycle authority or shared mutable reader access.

## Testing checklist
- Initial `Unknown` state for static doors/stairs/elevators/exits.
- Valid updates across all 7 dynamic entity types + `events::EventDispatcher` emission.
- Multi-source conflict detection (`EpistemicLabel::Conflicting`), freshness expiry (`EpistemicLabel::Stale`), out-of-order `event_time` rejection, snapshot immutability, invalid static ID/confidence rejection, and serialization round-trip/malformed input rejection.

## Verification checklist
- `./tools/verify-phase0.sh`: Passed on macOS host (`AppleClang 21.0.0`, `cmake`), including `15/15` CTest suites and dependency isolation.
- QNX SDP 8.0 target build (`qnx-sdp8-aarch64`): **OPEN GATE (NOT RUN)** — QNX SDP 8.0 toolchain unavailable on this macOS host.

## Documentation updates required
- Added `DOCS/architecture/phase-2.2-dynamic-building-state.md` and `DOCS/verification/phase-2.2-completion.md`.

## Success criteria
Dynamic state is attributable, versionable, explicit about uncertainty and staleness, and cannot alter MOC mission authority.

## Git commit policy
Committed on `phase-2.2/dynamic-building-state` only after all local build, test, dependency, link, and hygiene gates passed. Not pushed to remote.
