# FireVision C++ Developer Guide

**Baseline:** Phase 2.9 Production-Ready Building State Platform  
**Build System:** CMake >= 3.23 + `CMakePresets.json`  
**Compilers:** AppleClang / GCC (Host C++17 strict `-Werror`), QNX SDP 8.0 `qcc`/`q++` (Target)

## 1. Architectural Rules (Non-Negotiable)

1. **Strict Unidirectional Layering:** Dependencies strictly flow `Application -> Services -> Shared -> Domain -> Geometry -> Units`. See [Dependency Graph](../architecture/dependency-graph.md).
2. **Domain Isolation:** `shared/units/`, `shared/geometry/`, and `shared/domain/` must never depend on `qnx/`, `shared/interfaces/`, `shared/events/`, `shared/ipc/`, `gateway/`, `frontend/`, or `simulation/`.
3. **QNX SDP 8.0 Portability:** Never use Linux-only headers/APIs (`/proc/...`, `epoll`, `<sys/prctl.h>`) or Windows APIs. Use standard C++, POSIX `<sys/resource.h>` / `clock_gettime`, or `__QNXNTO__`-guarded QNX Neutrino primitives.
4. **Single Ownership:** Follow [Thread Ownership](../architecture/thread-ownership.md) — mutable managers must remain non-copyable (`core::kIsSingleOwnerNonCopyable<T>`) with documented ownership and acyclic locking.
5. **No Silent Shortcuts:** No `TODO` stubs in production paths, no relaxed `-Werror` flags, and never push synthetic/demo data without explicit `ProvenanceKind::SyntheticDemo`.

## 2. Building & Testing

### Full Host Verification Gate (Must Pass Before Every Commit)

```sh
./tools/verify-phase0.sh
```

This script verifies:
- Zero forbidden credentials/IDE files
- All relative Markdown links resolve
- `Units -> Geometry -> Domain` header isolation
- Rejection of plain `cmake` without QNX toolchain or explicit host-only preset
- Full build + all `29` CTest targets under strict warnings (`-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`)

### QNX SDP 8.0 Target Cross-Compilation

```sh
source /path/to/qnx800/qnxsdp-env.sh
cmake --preset qnx-sdp8-aarch64   # or qnx-sdp8-x86_64
cmake --build --preset qnx-sdp8-aarch64
```

## 3. Working With Core Subsystems

### Importing a Building (`building.json`)
Use `building_state::BuildingImporter::import_into_world_manager()` (see [Import Pipeline](../architecture/import-pipeline.md)). Validation failures populate structured `ImportReport` diagnostics or throw `ImportException` on `_or_throw` variants.

### Publishing & Subscribing to Events
Create an `events::EventBus`, subscribe with `events::EventFilter` capturing a `events::ScopedSubscription` RAII handle, and enqueue updates via `events::EventPublisher` (see [Event Bus](../architecture/event-bus.md)). Never acquire application state locks inside subscriber callbacks that also publish back to the same bus.

### Running Spatial Queries
Construct `building_state::BuildingQueryEngine` over an immutable `WorldStateSnapshot` and invoke `nearest_sensors`, `nearest_exits`, `nearest_occupants`, `occupants_inside_zone`, `rooms_in_radius`, or `sensors_near_fire` (see [Spatial Index](../architecture/spatial-index.md)).

### Recording Synchronized Time & Capturing Deltas
Attach explicit `time::TimeSyncMetadata` to `WorldStateManager::UpdateEnvelope` via `SimulationClock`, `RealClock`, `ReplayClock`, or `QnxClock`. Use `WorldStateManager::capture_delta_since()` / `delta_snapshot()` and `DeltaEncoder` / `DeltaMerger` for incremental state sync (see [Delta Engine](../architecture/delta-engine.md)).

### Adding Unit & Stress Tests
1. Add a standalone executable under [tests/unit/](../../tests/unit/) using the repository's `FV_ASSERT` harness and zero skipped assertions.
2. Register the executable and `add_test(...)` in [tests/unit/CMakeLists.txt](../../tests/unit/CMakeLists.txt).
3. Run `./tools/verify-phase0.sh` before committing.
