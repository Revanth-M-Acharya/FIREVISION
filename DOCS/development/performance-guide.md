# Performance & Capacity Guide

**Diagnostics Module:** `shared/diagnostics` (`firevision_diagnostics`)  
**Profiler Header:** [profiler.hpp](../../shared/diagnostics/include/firevision/diagnostics/profiler.hpp)  
**Stress Benchmark:** [phase2_9_8_stress_test.cpp](../../tests/unit/phase2_9_8_stress_test.cpp)

## 1. Bounded Capacity Envelopes

Every hot-path collection in FireVision enforces explicit compile-time or runtime capacity ceilings to prevent unbounded heap expansion on QNX RTOS targets:

| Bounded Resource | Limit Constant | Configured Ceiling | Module |
|---|---|---|---|
| Rooms per static collection | `kMaxRoomsPerCollection` | `16,384` | `qnx/building-state` (`room_model.hpp`) |
| Infrastructure items per family | `kMaxInfraItemsPerFamily` | `16,384` | `qnx/building-state` (`infrastructure_model.hpp`) |
| Dynamic entities | `kMaxDynamicEntities` | `131,072` | `qnx/building-state` (`dynamic_building_state.hpp`) |
| Registered sensors | `kMaxRegisteredSensors` | `32,768` | `qnx/building-state` (`sensor_layer.hpp`) |
| Checkpoint sensors | `kMaxCheckpointSensors` | `32,768` | `qnx/building-state` (`bsm_persistence.hpp`) |
| Delta transition ring | `kMaxDeltaHistoryEntries` | `512` | `qnx/building-state` (`world_state_manager.hpp`) |
| Update time history | `kMaxUpdateTimeHistory` | `1,024` | `qnx/building-state` (`world_state_manager.hpp`) |
| Spatial query cache | `SpatialCache` | `512` entries | `qnx/building-state` (`building_queries.cpp`) |
| EventBus queue (default / configurable) | `EventBusConfig::queue_capacity` | `32,768` in stress config | `shared/events` (`event_bus.hpp`) |
| Profiler sample history | `kDefaultMaxProfileSamples` | `8,192` | `shared/diagnostics` (`profiler.hpp`) |

## 2. Measurement Infrastructure (`PerformanceProfiler`)

Use `diagnostics::ScopedProfile` and `diagnostics::PerformanceProfiler` to measure latency, CPU microseconds, allocation counts, and RSS without perturbing business logic:

```cpp
firevision::diagnostics::PerformanceProfiler profiler;
{
    firevision::diagnostics::ScopedProfile scope(
        profiler, firevision::diagnostics::ProfileCategory::QueryTime, "nearest_sensors");
    auto matches = engine.nearest_sensors(origin, 10U);
}
auto report = profiler.build_report(); // min, max, mean, p50, p95, p99, CPU, allocations
```

Available `ProfileCategory` metrics:
- `Latency`
- `QueryTime`
- `SerializationTime`
- `ImportTime`
- `SnapshotTime`
- `DeltaTime`
- `EventDispatchTime`

## 3. Baseline Stress Telemetry (`host-only-debug`, AppleClang `-O0`)

Observed telemetry from `phase2_9_8_stress_test` exercising **100 floors**, **5,000 rooms**, **50,000 occupants**, **10,000 sensors**, **100 firefighters**, **2,000,000 EventBus events**, and **2,000 concurrent randomized updates with active snapshot/delta readers**:

- **Peak RSS:** `72,810,496 B` (~69.4 MiB)
- **Tracked Heap Allocations:** `2,774,547`
- **CPU Time:** `17,627,612 us`
- **Stability:** `0` crashes, `0` leaks, `0` deadlocks, `0` dropped events under `BackpressurePolicy::BlockUntilSpace`

> **Profiling Discipline:** Measure on Release (`host-only-release` / QNX target `qcc -O2`) before applying micro-optimizations. Note that `host-only-debug` runs unoptimized (`-O0`) with runtime assertions active.
