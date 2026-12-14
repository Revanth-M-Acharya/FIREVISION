# ADR-0002: SensorEventBus Temporary `std::unique_ptr` Storage & Future RTOS Pool Plan

- **Status:** Temporary Workaround (Active for QNX SDP 8.0 Verification)
- **Scope:** `shared/sensors/include/firevision/sensors/sensor_event_bus.hpp`, `shared/sensors/src/sensor_event_bus.cpp`

## Context

Under QNX SDP 8.0 (GCC 12.2, `-O2 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`), moving `SensorEvent` by value out of `buckets_` triggered `-Werror=maybe-uninitialized` on `SensorSample` scalar members (`raw_value`, `calibrated_value`, `frame_width`, `frame_height`, `frame_payload_bytes`, `target_count`). The false positive arises in GCC 12.2's SROA/uninit pass when inlining `std::optional<SensorSample>` move construction across `SensorEvent`.

## Current Temporary Implementation

```text
Current implementation
  │
  ▼
std::unique_ptr<SensorEvent> workaround in QueuedEntry
  │
  ▼
Reason: Eliminates GCC 12.2 -Wmaybe-uninitialized false positive on std::optional<SensorSample>
        by moving only an 8-byte pointer on queue insert/sort/pop with zero public API changes.
```

This is **not** the intended final RTOS design because `std::make_unique<SensorEvent>` performs a dynamic heap allocation per queued event.

## Future RTOS Optimization Plan

```text
Future RTOS optimization (post QNX verification)
  │
  ▼
Fixed-capacity preallocated object pool / slot ring buffer
  │
  ▼
Zero heap allocations on publish / insert / dequeue
  │
  ▼
Deterministic bounded latency & zero heap fragmentation
  │
  ▼
Public SensorEventBus API unchanged
```

1. Preallocate `queue_capacity` `SensorEvent` slots in a contiguous pool during `SensorEventBus` construction.
2. Store lightweight slot indices (`std::size_t` / handle) inside `QueuedEntry` so priority bucketing, timestamp ordering, eviction, and `pop_next_locked()` move only integer slot handles.
3. Preserve all public `SensorEventBus` signatures, replay journal, dead-letter queue, retry logic, IPC forwarding, and async shutdown semantics.
