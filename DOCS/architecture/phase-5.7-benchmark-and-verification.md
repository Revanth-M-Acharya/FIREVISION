# Phase 5.7 — Simulation Benchmarking, Replay Comparison & Monte Carlo Verification (`shared/simulation/benchmark/`, `verification/`)

**Subphase:** 5.7 (Simulation Benchmarks, Replay Comparison & Verification)  
**Primary Headers:** [simulation_benchmark.hpp](../../shared/simulation/include/firevision/simulation/benchmark/simulation_benchmark.hpp), [monte_carlo_verifier.hpp](../../shared/simulation/include/firevision/simulation/verification/monte_carlo_verifier.hpp), [simulation.hpp](../../shared/simulation/include/firevision/simulation/simulation.hpp)  
**Sources:** [simulation_benchmark.cpp](../../shared/simulation/src/benchmark/simulation_benchmark.cpp), [monte_carlo_verifier.cpp](../../shared/simulation/src/verification/monte_carlo_verifier.cpp)

## 1. Purpose & Boundary Discipline

Phase 5.7 equips `shared/simulation/` (`firevision_simulation`) with built-in determinism regression checks, scaled multi-floor stress benchmarking, counterfactual trace comparisons, and a downstream end-to-end runtime integration check feeding Phase 2 (`WorldStateManager`), maintaining strict Phase 5 isolation:

- Compiled against `shared/sensors` & lower `shared/` modules with zero `shared/digital_twin/` include paths or link dependencies.
- Zero Phase 6 mission dispatching or Phase 7 UI dependencies; zero hardware drivers.

## 2. Benchmarking & Verification Components

- **`SimulationBenchmarkRunner` ([simulation_benchmark.hpp](../../shared/simulation/include/firevision/simulation/benchmark/simulation_benchmark.hpp)):**
  - Measures per-tick wall latency (`avg_tick_us`, `p95_tick_us`, `max_tick_us`), throughput (`ticks_per_second`), peak sensor frame emission, burning compartments, evacuated occupant counts, and scores across `ScenarioCatalog` presets (`run_all_presets_suite`) and scaled stress configurations (20+ floors, 160+ rooms, 500+ agents).
- **`MonteCarloVerifier` ([monte_carlo_verifier.hpp](../../shared/simulation/include/firevision/simulation/verification/monte_carlo_verifier.hpp)):**
  - Executes multi-preset × multi-seed Monte Carlo sweeps (`run_sweep`) with optional randomized synthetic fault injection (`SensorFailure`, `PowerFailure`), asserting finite temperature/score physical invariants and dual-run binary `"FVTL"` replay equivalence (`verify_determinism`).
  - Computes structural and FNV-1a checksum differences between baseline and variant traces (`compare_traces`).
