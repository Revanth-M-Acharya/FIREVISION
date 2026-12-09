# Phase 2.9.7 — Performance Profiling Infrastructure

## Overview

Phase 2.9.7 introduces a measurement-only profiling framework inside `shared/diagnostics` without altering or optimizing business logic.

## Profiling Architecture

Implemented in [profiler.hpp](../../shared/diagnostics/include/firevision/diagnostics/profiler.hpp) and [profiler.cpp](../../shared/diagnostics/src/profiler.cpp):

- **`ProfileCategory`**:
  - `Latency`
  - `QueryTime`
  - `SerializationTime`
  - `ImportTime`
  - `SnapshotTime`
  - `DeltaTime`
  - `EventDispatchTime`
- **OS & Allocation Probes**:
  - **Memory**: `getrusage(RUSAGE_SELF)` (`ru_maxrss`, handling Darwin byte units vs POSIX KiB units cleanly), `mach_task_basic_info` on Apple hosts (`#if defined(__APPLE__)`), plus atomic global/thread-local heap counters tracking `total_allocations`, `total_deallocations`, `live_allocations`, and `total_allocated_bytes`.
  - **CPU**: `getrusage(RUSAGE_SELF)` user and system CPU microseconds (`CpuSample`).
  - **Allocation Count**: Standard C++ replaceable `operator new`/`operator delete` delegating to `std::malloc`/`std::free` while updating lock-free atomic counters (`g_total_allocations`, `g_total_deallocations`, `g_total_allocated_bytes`) and thread-local counters (`tl_allocations`, `tl_allocated_bytes`) with zero allocations inside hooks.
- **RAII Scope Profiler & Aggregation (`PerformanceProfiler`, `ScopedProfile`, `ProfileReport`)**:
  - Thread-safe bounded sample storage (`kDefaultMaxProfileSamples = 8192U`) with an atomic enable/disable toggle (`set_enabled`).
  - `CategorySummary` computes `min`, `max`, `mean`, `p50`, `p95`, `p99` wall latencies, CPU time, allocation count, and allocated bytes per category, exported via `ProfileReport::to_text_report()`.

## QNX SDP 8.0 Compatibility

- Zero Linux-only `/proc` reads and zero Windows APIs; uses standard POSIX `getrusage` (`<sys/resource.h>`) and standard C++ `<new>` / `<atomic>`.
