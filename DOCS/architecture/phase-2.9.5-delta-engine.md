# Phase 2.9.5 — Incremental State Updates (Delta Engine)

## Overview

Phase 2.9.5 adds an incremental **Delta Engine** to `qnx/building-state`, enabling both **Full Snapshots** and **Delta Snapshots** on `WorldStateManager` while storing only changed entities.

## Delta Engine Components

Implemented in [delta_engine.hpp](../../qnx/building-state/include/firevision/building_state/delta_engine.hpp) and [delta_engine.cpp](../../qnx/building-state/src/delta_engine.cpp):

- **`BuildingStateDelta` (`serialization::Serializable`, magic `0x4656444C`, contract `1.0.0`)**:
  - Stores only changed entries (`EntityDelta<T>` with `DeltaOp::Insert`, `DeltaOp::Update`, `DeltaOp::Delete`, `DeltaOp::NoOp`, optional `before`, optional `after`) across doors, elevators, stairs, exits, occupants, firefighters, commanders, sensors, zone conditions, and hazard regions.
  - Carries version bounds (`base_version`, `target_version`, `map_revision`, `delta_sequence`), timestamp, optional `TimeSyncMetadata`, and degraded state transitions.
- **`DeltaStatistics`**: Tracks `inserts`, `updates`, `deletes`, `noops`, `conflicts`, `rollbacks`, `encoded_bytes`, and `baseline_entity_count`.
- **`DeltaValidator`**: Verifies contract version compatibility, valid `BuildingId`, optional `TimeSyncMetadata` validity, duplicate entity ID prevention, and operation payload invariants.
- **`DeltaEncoder` & `DeltaDecoder`**:
  - `DeltaEncoder::compute_delta` computes O(N + M) hash-indexed diffs between snapshots omitting unchanged entities.
  - `DeltaEncoder::compose` compacts contiguous `BuildingStateDelta` transitions (`v0 -> v1 -> v2` into a net diff `v0 -> v2`, canceling `Insert + Delete` into `NoOp`).
  - Reuses existing `DynamicBuildingStateSerializer` and `EnvironmentSerializer` codecs on changed-entity subsets, protected by 64-bit FNV-1a integrity checksums.
- **`DeltaMerger`**:
  - `apply(base, delta, policy)` enforces `FailOnConflict`, `LastWriterWins`, and `KeepBase` conflict policies with atomic rollback on fail-closed conflict or version divergence.
  - `rollback(target, delta)` inverts `Insert -> Delete`, `Update -> Update(before)`, and `Delete -> Insert(before)` and restores `base_version`.

## `WorldStateManager` Integration

Updated [world_state_manager.hpp](../../qnx/building-state/include/firevision/building_state/world_state_manager.hpp) and [world_state_manager.cpp](../../qnx/building-state/src/world_state_manager.cpp):

- Added O(log N) single-entity `find_*` lookups on `DynamicBuildingStateTracker` and `EnvironmentModelTracker` so per-update incremental deltas record without copying full state snapshots.
- Maintains a bounded incremental transition ring (`kMaxDeltaHistoryEntries = 512U`).
- Supports **Full Snapshot** (`snapshot()`, `snapshot_at()`, `restore_from_snapshot()`) and **Delta Snapshot** (`delta_snapshot(since_bsm_version)`, `capture_delta_since(baseline)`, `apply_delta()`, `rollback_delta()`, `delta_statistics()`).
