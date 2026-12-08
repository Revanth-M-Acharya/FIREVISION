# Phase 2.9.4 — Time Synchronization

## Overview

Phase 2.9.4 promotes time from plain timestamps into a first-class synchronized contract across `shared/time` and `WorldStateManager` (`qnx/building-state`), making zero hidden assumptions about clock origin, wall/monotonic coupling, or synchronization status.

## First-Class Timing Contract (`shared/time`)

Implemented in [time_sync.hpp](../../shared/time/include/firevision/time/time_sync.hpp) and [time_sync.cpp](../../shared/time/src/time_sync.cpp), preserving all existing [time.hpp](../../shared/time/include/firevision/time/time.hpp) interfaces (`Duration`, `Timestamp`, `Clock`, `TimeProvider`, `DefaultTimeProvider`):

- **`TimeSyncMetadata`**:
  - `Timestamp timestamp`
  - `ClockId clock_id` + `ClockKind clock_kind` (`Simulation`, `Real`, `Replay`, `Qnx`)
  - `Timestamp monotonic_time` (`ClockDomain::Steady`)
  - `std::string source`
  - `std::uint64_t sequence_number`
  - `Duration latency`
  - `double confidence` (`[0.0, 1.0]`)
  - `ClockSyncStatus sync_status` (`Unsynchronized`, `Synchronizing`, `Synchronized`, `Degraded`, `Holdover`, `Faulted`)
- **Four Clock Implementations (`SynchronizedClock : Clock`)**:
  - `SimulationClock`: deterministic manual virtual clock (`set_time`, `advance_by`).
  - `RealClock`: system wall or steady clock initialized explicitly to `Unsynchronized` unless synchronized.
  - `ReplayClock`: trace playback clock with `seek`, `advance_to`, `step_by`, `set_playback_rate`, `pause`, `resume`.
  - `QnxClock`: uses `clock_gettime(CLOCK_MONOTONIC / CLOCK_REALTIME)` when compiled on `__QNXNTO__` (`QNX SDP 8.0`), with explicit non-native fallback flag (`is_native_qnx_kernel_clock()`) on host development builds.
- **`ClockSynchronizer` & `SynchronizedTimeProvider`**:
  - Estimates reference offset via exponential smoothing, bounds RTT/max error, transitions deterministically across `Unsynchronizing -> Synchronized -> Degraded -> Holdover -> Faulted`, and stamps complete `TimeSyncMetadata` envelopes.

## BSM Integration (`WorldStateManager`)

Updated [world_state_manager.hpp](../../qnx/building-state/include/firevision/building_state/world_state_manager.hpp) and [world_state_manager.cpp](../../qnx/building-state/src/world_state_manager.cpp):

- Added optional explicit `time::TimeSyncMetadata time_sync` field on `UpdateEnvelope` (backwards-compatible with 2-argument `{source_id, event_sequence}` construction).
- Every `WorldStateManager` mutation resolves and validates `TimeSyncMetadata` fail-closed before applying state changes, updates `last_update_time()`, appends to a bounded history (`kMaxUpdateTimeHistory = 1024U`), and embeds `last_update_time` and `update_time_history` inside `WorldStateSnapshot`.
