# Phase 2.9.7 Verification — Performance Profiling

**Branch:** `phase-2.9.7/performance-profiling`
**Status:** Host-only checks passed (28/28 CTest targets); QNX SDP 8.0 target compilation remains an open gate on macOS.

## Gate Results (`./tools/verify-phase0.sh`)

| Check | Result | Notes |
| --- | --- | --- |
| Secret / credential / IDE scan | PASS | No forbidden files |
| Markdown relative links | PASS | All relative links resolve |
| Units -> Geometry -> Domain isolation | PASS | Layer boundaries intact |
| Plain CMake silent host fallback rejection | PASS | Host opt-in guard active |
| Host-only CMake build (`AppleClang 21.0.0`, strict `-Werror`) | PASS | Zero warnings / zero errors |
| CTest suite | PASS | 28/28 passed (100%) |
| QNX SDP 8.0 (`QNX_HOST` / `QNX_TARGET` / `qcc`) | OPEN GATE (NOT RUN) | Toolchain unavailable on macOS host |

## Observed Baseline Metrics (`phase2_9_7_performance_profiling_test` on macOS Debug)

- **Memory**: `current_rss = 6,160,384 B`, `peak_rss = 10,321,920 B`, `total_allocs = 6,990`, `total_deallocs = 5,839`, `live_allocs = 1,151`, `total_alloc_bytes = 1,883,471 B`
- **CPU**: `user = 10,884 us`, `system = 76,226 us`, `total = 87,110 us`
- **Operation Latencies & Allocations**:
  - `ImportTime` (`5` runs, `synthetic_building_v1.json`): `mean = 720,458 ns`, `p50 = 585,625 ns`, `max = 1,274,792 ns`, `allocs = 3,804` (`615,220 B`)
  - `SnapshotTime` (`5` runs, 100 occupants + 20 sensors + fire hazard): `mean = 47,808 ns`, `p50 = 42,625 ns`, `allocs = 185` (`276,120 B`)
  - `DeltaTime` (`1` run, diff + apply): `wall = 430,375 ns`, `cpu = 431,000 ns`, `allocs = 437` (`49,816 B`)
  - `SerializationTime` (`2` runs, full checkpoint vs delta): `min = 37,500 ns`, `mean = 216,375 ns`, `max = 395,250 ns`, `allocs = 27` (`89,350 B`)
  - `QueryTime` (`10` spatial query batches): `min = 57,125 ns`, `mean = 91,245 ns`, `p50 = 57,750 ns`, `max = 388,292 ns` (cold build), `allocs = 1,161`
  - `EventDispatchTime` (`200` events publish + dispatch): `wall = 493,167 ns`, `allocs = 218` (`91,704 B`)
  - `Latency` (`64 KiB` controlled heap alloc): `wall = 297,875 ns`, `allocs = 1` (`65,536 B`)

## Open Gate

- Full QNX SDP 8.0 target cross-compilation (`qcc`/`q++`) remains deferred until executed on a host with QNX SDP 8.0 installed.
