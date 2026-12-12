# Phase 6.2 — Victim Prioritization Engine Architecture (`shared/mission/victim/`)

- **Status:** Complete & Verified
- **Parent Architecture:** [Phase 6 Architecture Freeze](phase-6-architecture-freeze.md)

## 1. Delivered Files

- `shared/mission/include/firevision/mission/victim/victim_strategy.hpp`
- `shared/mission/include/firevision/mission/victim/victim_prioritization_engine.hpp`
- `shared/mission/src/victim/victim_strategy.cpp`
- `shared/mission/src/victim/victim_prioritization_engine.cpp`
- `shared/mission/include/firevision/mission/mission.hpp` (updated umbrella include)
- `shared/mission/CMakeLists.txt` (added Phase 6.2 translation units)
- `tests/unit/phase6_2_victim_prioritization_test.cpp` (registered in `tests/unit/CMakeLists.txt`)

## 2. Responsibilities & Strategy Boundary

- `IVictimScoringStrategy`: Abstract stateless scoring contract enabling future Phase 8 ML/CV/Hybrid models to replace or augment the default `RuleBasedVictimScoringStrategy` without modifying `VictimPrioritizationEngine`.
- `RuleBasedVictimScoringStrategy`:
  - Combines per-victim telemetry (`temperature_k`, `smoke_density`, `co_ppm`, `visibility_m`, `collapse_risk`, `medical_severity`, `distance_to_exit_m`, `trapped`, `collapsed`, `accessible`, `missing`, `safe`, `rescued`) with conservative room-level `sensors::RoomHazardAssessment` maxima (including `tenable == false` escalation).
  - Classifies every occupant into one of the 8 `VictimPriorityBucket` tiers (`Critical`, `Trapped`, `Missing`, `High`, `Medium`, `Low`, `AlreadySafe`, `AlreadyRescued`).
  - Produces bounded `(priority_score, survivability, estimated_rescue_time_s, danger_index)` plus explainable `reasons` and `evidence`.
- `VictimPrioritizationEngine`:
  - Single-owner, non-copyable, movable, RAII engine owning `std::unique_ptr<IVictimScoringStrategy>`.
  - Consumes immutable `MissionInputSnapshot` (read-only) and produces `VictimPrioritizationResult` (`prioritized_victims`, explainable `MissionDecision` list, and `VictimPrioritizationSummary`).
  - Applies deterministic priority ordering: active victims ordered by `priority_score` descending, `bucket_urgency_rank` ascending, `danger_index` descending, `survivability` ascending, and `victim_id` ascending; terminal buckets (`AlreadySafe`, `AlreadyRescued`) placed last.
