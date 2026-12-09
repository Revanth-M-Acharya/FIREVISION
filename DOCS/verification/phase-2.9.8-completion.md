# Phase 2.9.8 Verification — Stress Testing

**Branch:** `phase-2.9.8/stress-testing`
**Status:** Host-only checks passed (29/29 CTest targets); QNX SDP 8.0 target compilation remains an open gate on macOS.

## Gate Results (`./tools/verify-phase0.sh`)

| Check | Result | Notes |
| --- | --- | --- |
| Secret / credential / IDE scan | PASS | No forbidden files |
| Markdown relative links | PASS | All relative links resolve |
| Units -> Geometry -> Domain isolation | PASS | Layer boundaries intact |
| Plain CMake silent host fallback rejection | PASS | Host opt-in guard active |
| Host-only CMake build (`AppleClang 21.0.0`, strict `-Werror`) | PASS | Zero warnings / zero errors |
| CTest suite | PASS | 29/29 passed (100%) |
| QNX SDP 8.0 (`QNX_HOST` / `QNX_TARGET` / `qcc`) | OPEN GATE (NOT RUN) | Toolchain unavailable on macOS host |

## Observed Stress Test Telemetry (`phase2_9_8_stress_test`)

- **Scale Exercised:** `100` floors, `5,000` rooms, `50,000` occupants, `10,000` sensors, `100` firefighters, `2,000,000` async `EventBus` events across 4 producer threads + dispatcher thread, plus `2,000` continuous randomized concurrent updates with simultaneous snapshot/delta readers.
- **Peak RSS:** `72,810,496 B` (~69.4 MiB)
- **Total Heap Allocations Tracked:** `2,774,547`
- **CPU Time:** `17,627,612 us`
- **Stability:** `0` crashes, `0` leaks (verified via repeated teardown `live_allocations` delta check), `0` deadlocks, `0` rejected/dropped events under backpressure.

## Open Gate

- Full QNX SDP 8.0 target cross-compilation (`qcc`/`q++`) remains deferred until executed on a host with QNX SDP 8.0 installed.
