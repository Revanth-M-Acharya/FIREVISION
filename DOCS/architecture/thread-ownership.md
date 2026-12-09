# Thread Ownership & Synchronization Guide

**Core Catalog:** [ownership.hpp](../../shared/core/include/firevision/core/ownership.hpp), [ownership.cpp](../../shared/core/src/ownership.cpp)  
**Verification:** [phase2_9_6_ownership_thread_safety_test.cpp](../../tests/unit/phase2_9_6_ownership_thread_safety_test.cpp)

## 1. Fundamental Ownership Rule

Every mutable object in FireVision has **exactly one unambiguous owner**. No hidden shared mutable ownership (`std::shared_ptr` of mutable state across service boundaries) is permitted:

- Ownership contracts (`OwnershipContract`: `component`, `owner`, `reader`, `writer`, `lifetime`, `thread_context`, `synchronization`, `lock_strategy`, `policy`) are queryable programmatically via `core::canonical_ownership_catalog()`.
- Compile-time trait `core::kIsSingleOwnerNonCopyable<T>` verifies via `static_assert` that stateful managers (`WorldStateManager`, `BuildingStateService`, `DynamicBuildingStateTracker`, `SensorRegistry`, `EnvironmentModelTracker`, `EventBus`, `BoundedEventQueue`, `AdaptiveSpatialIndex`, `SpatialCache`, `SimulationClock`, `RealClock`, `ReplayClock`, `QnxClock`, `ClockSynchronizer`, `Logger`, `ServiceLifecycle`, `PerformanceProfiler`) cannot be copied or copy-assigned.

## 2. Acyclic Lock Ordering Hierarchy

```mermaid
flowchart TB
  L1["1. BuildingStateService::service_mutex_"] --> L2["2. WorldStateManager::mutex_"]
  L2 --> L3a["3a. DynamicBuildingStateTracker::mutex_"]
  L2 --> L3b["3b. SensorRegistry::mutex_"]
  L2 --> L3c["3c. EnvironmentModelTracker::mutex_"]
  L2 -.->|"Enqueues only after state lock or non-blocking"| L3d["3d. EventBus::dispatch_mutex_ -> BoundedEventQueue::mutex_"]
  L3d -.->|"Releases ALL locks before subscriber callbacks"| Subs["Subscriber Callbacks (Reentrant Safe)"]
```

Leaf mutexes (`3a`, `3b`, `3c`, `SpatialCache::mutex_`, `AdaptiveSpatialIndex::build_mutex_`, `Logger::mutex_`, `ReplayClock::mutex_`, `ClockSynchronizer::mutex_`, `PerformanceProfiler::mutex_`) never nest into each other. Disk persistence I/O (`BsmCheckpointFileStore`) inside `BuildingStateService` executes outside `service_mutex_`.

## 3. Component Ownership Matrix

| Component | Owner | Reader | Writer | Lifetime | Thread | Synchronization | Lock Strategy | Policy |
|---|---|---|---|---|---|---|---|---|
| `BuildingStateService` | Service host process | Any status / IPC caller | Control thread (`configure`, `load_static_model`, `restore_checkpoint`) | Service active lifetime | Main + IPC threads | `std::mutex service_mutex_` | Outer lock before `WorldStateManager`; file I/O outside lock | `SingleOwnerMutexGuarded` |
| `WorldStateManager` | `BuildingStateService` (`unique_ptr`) or importer caller | Multi-thread snapshots & delta captures | Authorized state writers (`apply_*`, `apply_delta`, `rollback_delta`) | Owned session | Thread-agnostic | `std::mutex mutex_` | Coarse lock above trackers; callbacks never execute under lock | `SingleOwnerMutexGuarded` |
| `DynamicBuildingStateTracker` | `WorldStateManager` | `snapshot`, `find_*` | `WorldStateManager` mutations / restore | Bound to `WorldStateManager` | Guarded | `std::mutex mutex_` | Leaf lock below `WorldStateManager::mutex_` | `SingleOwnerMutexGuarded` |
| `SensorRegistry` | `WorldStateManager` | `get_sensor`, `list_sensors` | `register_sensor`, `ingest_measurement`, `restore` | Bound to `WorldStateManager` | Guarded | `std::mutex mutex_` | Leaf lock protecting map + sample ring | `SingleOwnerMutexGuarded` |
| `EnvironmentModelTracker` | `WorldStateManager` | `snapshot`, `find_*` | `zone_condition`, `hazard`, `restore` | Bound to `WorldStateManager` | Guarded | `std::mutex mutex_` | Leaf lock guarding zone/hazard maps | `SingleOwnerMutexGuarded` |
| `EventBus` | Host / coordinator | Copied subscriber list outside locks | Any thread (`publish`, `subscribe`, `unsubscribe`) | Joins async thread in `~EventBus()` | Multi-producer + optional worker | `queue_`, `sub_mutex_`, `dispatch_mutex_`, atomics | Zero locks held during subscriber callback invocation | `SingleOwnerMutexGuarded` |
| `BoundedEventQueue` | Owning `EventBus` | Batch drainer (`drain_up_to`, `try_pop`) | Multi-producer (`push`) | Bound to `EventBus` | Multi-thread | `mutex_` + `condition_variable` | O(1) priority bucket deque; shutdown wakeups | `SingleOwnerMutexGuarded` |
| `BuildingQueryEngine::SpatialAccelState` | `BuildingQueryEngine` (`unique_ptr`) | Multi-thread `const` queries | Lazy `std::call_once` initialization | Query engine lifetime | Multi-reader safe | `std::once_flag` + `SpatialCache` mutex | Write-once spatial build over immutable snapshot | `SingleWriterMultiReader` |
| `AdaptiveSpatialIndex` | `SpatialAccelState` / builder | Multi-thread `const` queries | `insert`, `clear`, lazy `ensure_built()` | Index lifetime | Single builder / multi-reader | `mutable std::mutex build_mutex_` | Held only while building structure | `SingleWriterMultiReader` |
| `SpatialCache` | `SpatialAccelState` | `get`, `statistics` | `put`, `sync_version` | Bound to `SpatialAccelState` | Multi-thread | `mutable std::mutex mutex_` | Leaf LRU cache mutex | `SingleOwnerMutexGuarded` |
| `SimulationClock` | Test / harness | `now`, `sync_status` | `set_time`, `advance_by` | Simulation scope | Single writer / multi-reader | `std::atomic` | Lock-free acquire/release | `ConcurrentLockFreeAtomic` |
| `ReplayClock` | Replay controller | `now`, `playback_rate` | `seek`, `step_by`, `pause`, `resume` | Replay session | Multi-thread | `mutable std::mutex mutex_` | Leaf mutex | `SingleOwnerMutexGuarded` |
| `ClockSynchronizer` | Time sync harness | `report`, `adjust_to_reference` | `record_sample`, `mark_holdover`, `reset` | Sync session | Multi-thread | `mutable std::mutex mutex_` | Leaf mutex | `SingleOwnerMutexGuarded` |
| `PerformanceProfiler` | Global / bench owner | `build_report` | `record`, `clear`, `set_enabled` | Process / session | Multi-thread | `mutable std::mutex mutex_` + atomic toggle | Leaf mutex (`kDefaultMaxProfileSamples = 8192U`) | `SingleOwnerMutexGuarded` |
| `ServiceLifecycle` | `ManagedService` | `is_running`, `health` | `start`, `request_shutdown`, `set_health` | Process lifetime | Multi-thread | `std::atomic` | Lock-free atomics | `ConcurrentLockFreeAtomic` |
