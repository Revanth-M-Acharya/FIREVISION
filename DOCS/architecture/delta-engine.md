# Delta Engine & Synchronized Time Guide

**Modules:** `qnx/building-state` (`DeltaEngine`), `shared/time` (`SynchronizedTime`)  
**Headers:** [delta_engine.hpp](../../qnx/building-state/include/firevision/building_state/delta_engine.hpp), [world_state_manager.hpp](../../qnx/building-state/include/firevision/building_state/world_state_manager.hpp), [time_sync.hpp](../../shared/time/include/firevision/time/time_sync.hpp)

## 1. Overview

The Delta Engine eliminates redundant full-snapshot serialization by representing state transitions incrementally as versioned, checksummed `BuildingStateDelta` envelopes paired with first-class `TimeSyncMetadata`. `WorldStateManager` supports both **Full Snapshots** and **Delta Snapshots** seamlessly.

## 2. Delta Lifecycle & Composition

```mermaid
flowchart LR
  S0["Snapshot v0"] --> Mut["WorldStateManager Update\n(with TimeSyncMetadata)"]
  Mut --> S1["Snapshot v1"]
  S0 -.->|"DeltaEncoder::compute_delta(v0, v1)"| D01["BuildingStateDelta\n(v0 -> v1)"]
  D01 --> Ser["Binary Wire Frame\n(Magic 0x4656444C, Contract 1.0.0, FNV-1a Checksum)"]
  Ser --> Dec["DeltaDecoder + DeltaValidator"]
  Dec --> Merge["DeltaMerger::apply\n(FailOnConflict | LastWriterWins | KeepBase)"]
  Merge --> S1B["Converged State v1"]
  Merge -->|"Conflict or Rollback"| RB["DeltaMerger::rollback\n(Restores v0 Atomically)"]
```

## 3. Core Components (`delta_engine.hpp`)

- **`BuildingStateDelta`:**
  - Wire magic `kBuildingDeltaMagic = 0x4656444CU` (`"FVDL"`), contract `kBuildingDeltaContractVersion{1U, 0U, 0U}`, bounded payload limit `kMaxDeltaBytes = 32 MiB`.
  - Records changed `EntityDelta<T>` entries (`DeltaOp::Insert`, `Update`, `Delete`, `NoOp`) with optional `before`/`after` payloads across doors, elevators, stairs, exits, occupants, firefighters, commanders, sensors, zone conditions, and hazard regions.
  - Embeds `base_version`, `target_version`, `map_revision`, `delta_sequence`, timestamp, optional `TimeSyncMetadata`, and degraded transitions.
- **`DeltaEncoder` & `DeltaDecoder`:**
  - O(N + M) hash-indexed diff computation omitting unchanged entities.
  - `compose()` compacts sequential transitions (`v0 -> v1 -> v2` becomes net `v0 -> v2`, canceling temporary `Insert + Delete` pairs into `NoOp`).
  - Reuses existing `DynamicBuildingStateSerializer` and `EnvironmentSerializer` codecs on changed subsets protected by 64-bit FNV-1a checksums.
- **`DeltaValidator`:** Checks contract compatibility, valid `BuildingId`, valid `TimeSyncMetadata` (when present), duplicate ID absence, and op invariants.
- **`DeltaMerger`:** Enforces `ConflictResolutionPolicy::FailOnConflict`, `LastWriterWins`, or `KeepBase`, rolling back atomically on fail-closed conflicts. `rollback()` inverts `Insert -> Delete`, `Update -> Update(before)`, and `Delete -> Insert(before)`.
- **`DeltaStatistics`:** Counts `inserts`, `updates`, `deletes`, `noops`, `conflicts`, `rollbacks`, `encoded_bytes`, and `baseline_entity_count`.

## 4. `WorldStateManager` Snapshot Modes

- **Full Snapshot:** `snapshot()`, `snapshot_at(timestamp)`, `restore_from_snapshot(snapshot)`
- **Delta Snapshot:** Bounded transition ring (`kMaxDeltaHistoryEntries = 512U`) accessed via `delta_snapshot(since_bsm_version)`, `capture_delta_since(baseline)`, `apply_delta(delta, policy)`, `rollback_delta(delta)`, and `delta_statistics()`.

## 5. First-Class Time Synchronization Contract (`shared/time`)

Every `UpdateEnvelope` in `WorldStateManager` resolves and validates `TimeSyncMetadata` (`timestamp`, `clock_id`, `clock_kind`, `monotonic_time`, `source`, `sequence_number`, `latency`, `confidence` in `[0.0, 1.0]`, and `ClockSyncStatus`):
- `SimulationClock`: deterministic manual virtual time (`set_time`, `advance_by`)
- `RealClock`: OS wall/steady clock initialized explicitly `Unsynchronized` unless synced
- `ReplayClock`: trace playback (`seek`, `step_by`, `set_playback_rate`, `pause`, `resume`)
- `QnxClock`: native `clock_gettime` under `__QNXNTO__`, with explicit host fallback indicator (`is_native_qnx_kernel_clock()`)
- `ClockSynchronizer` & `SynchronizedTimeProvider`: smooth offset estimation and deterministic sync state transitions (`Unsynchronized -> Synchronizing -> Synchronized -> Degraded -> Holdover -> Faulted`).
