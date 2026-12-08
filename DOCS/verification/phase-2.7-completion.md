# Phase 2.7 — Persistence Completion Report

## Objective
Persist and restore BSM data using existing serialization and repository storage boundaries.

## Scope
`BsmCheckpoint`, `BsmCheckpointSerializer`, and `BsmCheckpointFileStore` under `qnx/building-state/`.

## Out of scope
Replacing the append-only Emergency Black Box, changing its audit role, selecting a new database without approval, cloud synchronization, and claiming target power-fail durability not verified on QNX SDP 8.0.

## Implementation tasks
- Implemented versioned, FNV-1a checksum-protected `BsmCheckpointSerializer` (`0x4656434B` `"FVCK"`, `ContractVersion{1, 0, 0}`) and atomic temp-file/rename `BsmCheckpointFileStore` in `qnx/building-state/include/firevision/building_state/bsm_persistence.hpp` and `src/bsm_persistence.cpp`.

## Expected deliverables
- Versioned checkpoint model, binary serializer, bounded file store, unit/fault tests, and architecture/completion docs.

## Development checklist
- No silent schema reinterpretation; unsupported versions, bit corruption, and truncated records fail cleanly.
- Bounded memory/storage (`kMaxCheckpointBytes = 32 MiB`, `kMaxCheckpointSensors = 2048`).
- Preserves separation from the append-only Emergency Black Box.

## Testing checklist
- Deterministic serialization output & full round-trip (serializer + file store).
- Single-bit corruption (checksum mismatch), truncation, capacity limit (`max_bytes`), missing file (`NotFound`), and interrupted `.tmp` tolerance leaving prior valid checkpoint intact.

## Verification checklist
- `./tools/verify-phase0.sh`: Passed on macOS host (`AppleClang 21.0.0`, `cmake`), including `20/20` CTest suites and dependency isolation.
- QNX SDP 8.0 target build (`qnx-sdp8-aarch64`) & target filesystem durability: **OPEN GATE (NOT RUN)** — QNX SDP 8.0 toolchain unavailable on this macOS host.

## Documentation updates required
- Added `DOCS/architecture/phase-2.7-persistence.md` and `DOCS/verification/phase-2.7-completion.md`.

## Success criteria
Supported BSM state restores safely and versionably without weakening Black Box append-only audit guarantees.

## Git commit policy
Committed on `phase-2.7/persistence` only after all local build, test, dependency, link, and hygiene gates passed. Not pushed to remote.
