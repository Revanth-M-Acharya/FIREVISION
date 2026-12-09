# Phase 2.9.6 — Ownership & Thread Safety Architecture

## Design Rule: Single Unambiguous Owner

Every mutable object in FireVision has **exactly one owner**. No hidden shared ownership exists across services, BSM state trackers, spatial indices, clocks, or the event bus:

- Ownership contracts are formalized in [ownership.hpp](../../shared/core/include/firevision/core/ownership.hpp) (`AccessPolicy`, `OwnershipContract`, `kIsSingleOwnerNonCopyable`, and `canonical_ownership_catalog()` in [ownership.cpp](../../shared/core/src/ownership.cpp)).
- Compile-time `static_assert` guarantees in [phase2_9_6_ownership_thread_safety_test.cpp](../../tests/unit/phase2_9_6_ownership_thread_safety_test.cpp) verify that every mutable stateful manager is non-copyable (`!std::is_copy_constructible_v` and `!std::is_copy_assignable_v`).
- `BuildingQueryEngine` holds exclusive `std::unique_ptr<SpatialAccelState>` ownership of its spatial indices and `SpatialCache`, while `BuildingStateService` guards all lifecycle state and `std::unique_ptr<WorldStateManager>` transitions with `service_mutex_` (moving file I/O outside locks).
- `AdaptiveSpatialIndex::ensure_built()` synchronizes lazy tree/grid construction under `build_mutex_` and releases the lock before queries execute.

## Complete Ownership & Thread-Safety Matrix

| Component | Owner | Reader | Writer | Lifetime | Thread | Synchronization | Lock Strategy | Reader/Writer Policy |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `BuildingStateService` | Service process host | Any status / IPC thread (`current_snapshot`, `state_snapshot`) | Host control thread (`load_static_model`, `restore_checkpoint`, `on_configure`, `on_shutdown`) | Service process active lifetime | Service main + IPC poll thread | `std::mutex service_mutex_` | Outer lock before `WorldStateManager::mutex_`; disk I/O runs outside lock | `SingleOwnerMutexGuarded` |
| `WorldStateManager` | `BuildingStateService` (`unique_ptr`) or importer caller | Multi-thread `snapshot`, `snapshot_at`, `capture_delta_since`, `delta_snapshot` | Authorized writers (`apply_*`, `register_sensor`, `apply_delta`, `rollback_delta`) | Owned service session | Thread-agnostic | `std::mutex mutex_` | Coarse state lock acquired before trackers; never executes `EventBus` callbacks under lock | `SingleOwnerMutexGuarded` |
| `DynamicBuildingStateTracker` | `WorldStateManager` (value member) | `WorldStateManager` `snapshot` & `find_*` | `WorldStateManager` updates / restore | Same as `WorldStateManager` | Guarded under `WorldStateManager` | `std::mutex mutex_` | Leaf lock beneath `WorldStateManager::mutex_` | `SingleOwnerMutexGuarded` |
| `SensorRegistry` | `WorldStateManager` (value member) | `WorldStateManager` `get_sensor` / `list_sensors` | `WorldStateManager` register / health / ingest / restore | Same as `WorldStateManager` | Guarded under `WorldStateManager` | `std::mutex mutex_` | Leaf lock protecting sensor map & bounded measurement ring | `SingleOwnerMutexGuarded` |
| `EnvironmentModelTracker` | `WorldStateManager` (value member) | `WorldStateManager` `snapshot` / `find_*` | `WorldStateManager` zone condition / hazard / restore | Same as `WorldStateManager` | Guarded under `WorldStateManager` | `std::mutex mutex_` | Leaf lock guarding zone/hazard maps | `SingleOwnerMutexGuarded` |
| `EventBus` | Host / coordinator | Subscriber callbacks run outside locks on copied snapshot | Any publisher (`publish`, `subscribe`, `unsubscribe`) | Host scope; joins async thread in `~EventBus()` | Multi-producer + optional async dispatcher thread | `queue_`, `sub_mutex_`, `dispatch_mutex_`, atomics | Never holds locks during callback invocation; re-entrancy safe | `SingleOwnerMutexGuarded` |
| `BoundedEventQueue` | Owning `EventBus` (value member) | Dispatcher drainer (`drain_up_to`, `try_pop`) | Producers (`push`) | Same as `EventBus` | Multi-producer, batch drainer | `std::mutex mutex_` + `std::condition_variable` | O(1) 4-bucket priority deque; explicit shutdown wakeup | `SingleOwnerMutexGuarded` |
| `BuildingQueryEngine::SpatialAccelState` | `BuildingQueryEngine` (`unique_ptr`) | Multi-thread `const` queries | Lazy `std::call_once` initialization | Bound to `BuildingQueryEngine` | Multi-reader safe after build | `std::once_flag init_flag` + cache lock | Write-once initialization over immutable `WorldStateSnapshot` | `SingleWriterMultiReader` |
| `AdaptiveSpatialIndex` | `SpatialAccelState` or builder caller | Multi-thread `const` queries | Builder (`insert`, `clear`) + lazy `ensure_built()` | Query context lifetime | Single builder / multi-reader | `mutable std::mutex build_mutex_` | Acquired only inside `ensure_built()`, released before dispatch | `SingleWriterMultiReader` |
| `SpatialCache` | `SpatialAccelState` (value member) | Query threads (`get`, `statistics`) | Query threads (`put`, `sync_version`) | Same as `SpatialAccelState` | Multi-thread safe | `mutable std::mutex mutex_` | Leaf LRU mutex | `SingleOwnerMutexGuarded` |
| `SimulationClock` | Simulation harness / `SynchronizedTimeProvider` | Consumers (`now`, `sync_status`) | Simulation stepper (`set_time`, `advance_by`) | Simulation lifetime | Single writer / multi-reader | `std::atomic<uint64_t>` / `std::atomic<ClockSyncStatus>` | Lock-free acquire/release | `ConcurrentLockFreeAtomic` |
| `ReplayClock` | Replay controller / `SynchronizedTimeProvider` | Consumers (`now`, `is_paused`, `playback_rate`) | Replay controller (`seek`, `step_by`, `pause`, `resume`) | Replay session | Multi-thread safe | `mutable std::mutex mutex_` | Leaf mutex | `SingleOwnerMutexGuarded` |
| `ClockSynchronizer` | Time sync harness | Consumers (`report`, `adjust_to_reference`) | Sync sampler (`record_sample`, `mark_holdover`, `reset`) | Sync session | Multi-thread safe | `mutable std::mutex mutex_` | Leaf mutex | `SingleOwnerMutexGuarded` |
| `Logger` | `ManagedService` / host | Sink dispatch | Any thread (`log`, `error`, `add_sink`) | Process lifetime | Multi-thread safe | `mutable std::mutex mutex_` | Leaf mutex around sink writes | `SingleOwnerMutexGuarded` |
| `ServiceLifecycle` | `ManagedService` / host | IPC / watchdog (`is_running`, `health`) | Controller (`start`, `request_shutdown`, `set_health`) | Process lifetime | Multi-thread safe | `std::atomic<bool>` / `std::atomic<HealthState>` | Lock-free atomics | `ConcurrentLockFreeAtomic` |

## Acyclic Lock Ordering Hierarchy

Deadlock prevention is guaranteed by strict partial lock ordering (outer locks may only acquire inner locks below them):

1. `BuildingStateService::service_mutex_`
2. `WorldStateManager::mutex_`
3. Leaf BSM / Infra locks (never nest into each other):
   - `DynamicBuildingStateTracker::mutex_`
   - `SensorRegistry::mutex_`
   - `EnvironmentModelTracker::mutex_`
   - `EventBus::dispatch_mutex_` → `BoundedEventQueue::mutex_` (and `EventBus::sub_mutex_` independently; **zero** locks held during subscriber callback execution)
   - `SpatialCache::mutex_`, `AdaptiveSpatialIndex::build_mutex_`, `Logger::mutex_`, `ReplayClock::mutex_`, `ClockSynchronizer::mutex_`
