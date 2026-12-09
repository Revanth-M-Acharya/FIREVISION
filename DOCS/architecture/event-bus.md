# Event Bus Guide

**Module:** `shared/events` (`firevision_events`)  
**Header:** [event_bus.hpp](../../shared/events/include/firevision/events/event_bus.hpp)  
**Implementation:** [event_bus.cpp](../../shared/events/src/event_bus.cpp)

## 1. Overview

`EventBus` provides deterministic, thread-safe publish/subscribe messaging with O(1) priority-bucketed bounded queues, configurable backpressure policies, topic wildcard filtering, and RAII subscriptions—with zero mission business logic embedded in the bus itself.

## 2. Priority Queue & Backpressure Architecture

```mermaid
flowchart LR
  Prod["Producers (Multi-Thread)\nEventPublisher / publish()"] --> Queue["BoundedEventQueue\n(mutex_ + condition_variable)"]
  subgraph Buckets["O(1) Priority Buckets"]
    C["Critical"]
    H["High"]
    N["Normal"]
    L["Low"]
  end
  Queue --> Buckets
  Buckets -->|"Strict Priority FIFO Drain\n(Critical -> High -> Normal -> Low)"| Disp["Dispatcher\n(Sync dispatch_pending() or Async Worker)"]
  Disp -->|"Lock-Free Snapshot Iteration\n(Zero Locks Held)"| Subs["Subscribers (ScopedSubscription)\nMatched via EventFilter"]
```

When `BoundedEventQueue` reaches `capacity`, one of four deterministic `BackpressurePolicy` strategies applies:
1. **`RejectNewest`:** Increments `rejected_count`, leaves queue untouched, returns `PublishResult{accepted=false}`.
2. **`DropLowestPriority`:** Scans buckets `Low -> Normal -> High -> Critical` in O(1) and evicts the oldest lower-priority item if available (or rejects if incoming is strictly lowest priority and buckets contain equal/higher items).
3. **`DropOldest`:** Evicts the oldest item from the lowest occupied bucket unconditionally in O(1) so newer telemetry supersedes stale telemetry.
4. **`BlockUntilSpace`:** Waits up to `block_timeout` on `space_cv_` before falling back to rejection on timeout or shutdown.

## 3. Event Metadata & Supported Event Kinds

Every `BusEvent` carries `EventMetadata`:
- Monotonic atomic `sequence_number` (`std::uint64_t`)
- `EventTimestamp` (`time::Timestamp`)
- `EventSource` (`component`, `instance_id`, `entity_id`)
- Hierarchical `Topic` (`exact`, `prefix.*`, or `*` matching)
- `EventPriority` (`Low`, `Normal`, `High`, `Critical`)
- `correlation_id` and key-value `attributes`

All `16` infrastructure `SupportedEventKind` values map deterministically via `event_code()` and `default_topic()`:
- State & Occupancy: `OccupantMoved`, `FirefighterMoved`, `SensorUpdated`, `BuildingUpdated`
- Environment & Hazard: `SmokeChanged`, `FireChanged`, `HazardChanged`, `EnvironmentChanged`
- Mission Lifecycle Signals (infrastructure topics only): `MissionRequested`, `MissionCancelled`
- System & Persistence: `CheckpointSaved`, `CheckpointLoaded`, `ConfigurationChanged`, `ServiceStarted`, `ServiceStopped`, `HealthChanged`

## 4. Lock-Safe Dispatch Guarantees

- **Adapter Bridge:** `EventBus` implements `events::EventDispatcher` so `WorldStateManager` can emit updates without changing public interfaces.
- **No Lock-Held Callbacks:** Before invoking subscriber callbacks, `EventBus` drains up to `max_batch_size` events and copies matching `IBusSubscriber` shared pointers under short mutex guards, releasing **all** internal mutexes prior to execution. Subscribers can safely call back into `publish()` or `unsubscribe()` without risking deadlock.
- **Shutdown Ordering:** `stop_async_dispatcher()` marks queue shutdown, wakes any blocked `BlockUntilSpace` producers, and joins the worker thread cleanly (called automatically in `~EventBus()`).
