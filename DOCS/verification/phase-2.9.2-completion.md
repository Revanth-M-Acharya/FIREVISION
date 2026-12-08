# Phase 2.9.2 Verification — Event Bus

**Branch:** `phase-2.9.2/event-bus`
**Status:** Host-only checks passed (23/23 CTest targets); QNX SDP 8.0 target compilation remains an open gate on macOS.

## Gate Results (`./tools/verify-phase0.sh`)

| Check | Result | Notes |
| --- | --- | --- |
| Secret / credential / IDE scan | PASS | No forbidden files |
| Markdown relative links | PASS | All relative links resolve |
| Units -> Geometry -> Domain isolation | PASS | Layer boundaries intact |
| Plain CMake silent host fallback rejection | PASS | Host opt-in guard active |
| Host-only CMake build (`AppleClang 21.0.0`, strict `-Werror`) | PASS | Zero warnings / zero errors |
| CTest suite | PASS | 23/23 passed (100%, 0.44s) |
| QNX SDP 8.0 (`QNX_HOST` / `QNX_TARGET` / `qcc`) | OPEN GATE (NOT RUN) | Toolchain unavailable on macOS host |

## Phase 2.9.2 Test Coverage (`phase2_9_2_event_bus_test`)

1. **Event Catalog Completeness:** All 16 `SupportedEventKind` descriptors map deterministically to unique codes, topic names, and roundtrip lookup.
2. **Priority & FIFO Ordering:** `Critical > High > Normal > Low` delivery order and FIFO ordering within equal priority, monotonic sequence numbers, and `EventBusStatistics` verification.
3. **Topic Wildcards & RAII Subscriptions:** `bsm.*` prefix matching, minimum priority & source filters, and automatic unsubscription via `ScopedSubscription`.
4. **Bounded Queue Backpressure:** Verified `RejectNewest`, `DropOldest`, `DropLowestPriority`, and concurrent `BlockUntilSpace` wakeup when consumer drains capacity.
5. **Concurrent Producers & Async Dispatcher:** Four concurrent producer threads (1000 events total) drained asynchronously with zero drops and monotonic sequence numbers.
6. **BSM Integration:** Passed `EventBus` via `EventDispatcher*` into `BuildingImporter::import_into_world_manager` and verified `WorldStateManager::apply_occupant_update` event delivery to both `EventListener` and `IBusSubscriber`.

## Open Gate

- Full QNX SDP 8.0 target cross-compilation (`qcc`/`q++`) remains deferred until executed on a host with QNX SDP 8.0 installed.
