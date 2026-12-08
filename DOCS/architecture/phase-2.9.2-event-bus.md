# Phase 2.9.2 — Event Bus

## Overview

Phase 2.9.2 upgrades `shared/events` from header-only event interfaces into a production-grade **Event Bus** infrastructure while preserving backwards compatibility with `Event`, `EventType`, `EventListener`, `EventSubscription`, `EventQueue`, and `EventDispatcher`.

No mission execution logic is implemented here; `MissionRequested` and `MissionCancelled` exist strictly as typed infrastructure event topics and codes.

## Architecture & Components

All new symbols live in `firevision::events` (`shared/events/include/firevision/events/event_bus.hpp` and `shared/events/src/event_bus.cpp`), compiled into static library target `firevision_events`:

- **Topic & Priority Scheduling**:
  - `Topic`: hierarchical dot-separated topics supporting exact match, prefix wildcard (`prefix.*`), and global wildcard (`*`).
  - `EventPriority`: `Low`, `Normal`, `High`, `Critical`.
- **Metadata & Catalog (`SupportedEventKind`)**:
  - `EventMetadata`: atomic monotonic `SequenceNumber`, `EventTimestamp` (`time::Timestamp`), `EventSource` (`component`, `instance_id`, `entity_id`), `Topic`, `EventPriority`, `correlation_id`, and key-value `attributes`.
  - All 16 supported event descriptors: `OccupantMoved`, `FirefighterMoved`, `SensorUpdated`, `SmokeChanged`, `FireChanged`, `HazardChanged`, `EnvironmentChanged`, `MissionRequested`, `MissionCancelled`, `BuildingUpdated`, `CheckpointSaved`, `CheckpointLoaded`, `ConfigurationChanged`, `ServiceStarted`, `ServiceStopped`, `HealthChanged`.
- **O(1) Bounded Priority Queue & Backpressure (`BoundedEventQueue`, `BoundedLegacyEventQueue`)**:
  - Four per-priority `std::deque` buckets enable **O(1)** push, **O(1)** priority-FIFO pop, **O(1)** `DropLowestPriority`, and **O(1)** `DropOldest` eviction.
  - Configurable `BackpressurePolicy`: `RejectNewest`, `DropLowestPriority`, `DropOldest`, `BlockUntilSpace` (with bounded wait timeout).
- **Filtering & RAII Subscriptions**:
  - `EventFilter`: matches topic wildcard pattern, optional `SupportedEventKind`, minimum `EventPriority`, optional `source_component`, and custom predicate.
  - `IBusSubscriber` & `FunctionSubscriber` adapters plus RAII move-only `ScopedSubscription`.
- **Thread-Safe Dispatcher & Publisher (`EventBus`, `EventPublisher`)**:
  - `EventBus` implements `events::EventDispatcher` cleanly so `WorldStateManager` and `DynamicBuildingStateTracker` enqueue events non-blockingly under their state locks without risking lock inversion.
  - Supports both deterministic synchronous draining (`dispatch_pending()`, `dispatch_up_to()`) and optional background worker dispatching (`start_async_dispatcher()` / `stop_async_dispatcher()`).

## QNX SDP 8.0 Compatibility

- Uses standard C++ synchronization (`std::mutex`, `std::condition_variable`, `std::atomic`, `std::thread`) with zero Linux-only or Windows APIs.
- Compatible with C++17 (active root `CMakeLists.txt`) and C++20 for QNX SDP 8.0 targets.
