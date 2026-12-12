# Phase 6.1 — Mission Domain Model Architecture (`shared/mission/domain/`)

- **Status:** Complete & Verified (Host C++17 `-Werror`, C++20 `ASan+UBSan`, `TSan`, Clang Static Analyzer, macOS `leaks`)
- **Contract Version:** `1.0.0` (`kMissionContractVersion{1U, 0U, 0U}`)
- **Binary Magic Headers:**
  - `kMissionDomainMagic = 0x46564D4EU` (`"FVMN"`)
  - `kMissionRecorderMagic = 0x46564D52U` (`"FVMR"`)

## 1. Module & Dependency Placement

`shared/mission/` is wired into root `CMakeLists.txt` strictly after `shared/simulation` and before `qnx/*`:

```text
shared/units -> shared/geometry -> shared/domain -> shared/core / time / events / serialization / interfaces / validation
-> shared/sensors -> shared/digital_twin -> shared/simulation -> shared/mission -> qnx/ -> gateway/ -> frontend/
```

No reverse dependencies exist from `shared/mission/` to `qnx/`, `gateway/`, or `frontend/`. No hardware, physical sensor, camera, networking, or UI dependencies exist.

## 2. Delivered Files

- `shared/mission/CMakeLists.txt`
- `shared/mission/README.md`
- `shared/mission/include/firevision/mission/mission_types.hpp`
- `shared/mission/include/firevision/mission/mission.hpp`
- `shared/mission/include/firevision/mission/domain/mission_domain_types.hpp`
- `shared/mission/include/firevision/mission/domain/mission_codec.hpp`
- `shared/mission/src/domain/mission_domain_types.cpp`
- `shared/mission/src/domain/mission_codec.cpp`
- `tests/unit/phase6_1_mission_domain_test.cpp`

## 3. Domain Types & Contracts (32 Core Types + Support Types)

1. `MissionID` — 64-bit mission identifier and typed wrapper.
2. `MissionStatus` — 13-state FSM (`Created`, `Queued`, `Planned`, `Assigned`, `Active`, `Executing`, `Paused`, `Blocked`, `Rerouting`, `Completed`, `Cancelled`, `Failed`, `Aborted`).
3. `MissionPriority` — Priority tier and normalized urgency score.
4. `MissionObjective` + `MissionKind` (9 categories: rescue, evacuation, suppression, reconnaissance, containment, medical, ventilation, hazmat, staging).
5. `MissionAssignment` — Immutable responder-to-mission binding.
6. `MissionResult` — Completion status, outcome summary, and metrics.
7. `MissionMetadata` — Source, version, tags, and provenance.
8. `VictimProfile` + `VictimPriorityBucket` (8 tiers: `Critical`, `High`, `Medium`, `Low`, `AlreadySafe`, `AlreadyRescued`, `Missing`, `Trapped`).
9. `ResponderProfile` — Firefighter identity, SCBA, vitals, equipment, and availability snapshot.
10. `MissionZone` — Target zone/floor/room scope.
11. `MissionCheckpoint` — Waypoint/milestone state.
12. `MissionProgress` — Completion percentage and step tracking.
13. `MissionStatistics` — Aggregate counts and timings.
14. `MissionConstraints` — Hard/soft operational bounds (max risk, min SCBA reserve, max responders).
15. `MissionSnapshot` — Atomic immutable snapshot output of the Mission Engine.
16. `MissionState` — Per-mission immutable state record.
17. `MissionCommand` — Advisory command descriptor.
18. `MissionRecommendation` + `CommandRecommendationKind` (11 advisory kinds, strictly `advisory_only = true`).
19. `MissionScore` — Multi-factor tactical score breakdown.
20. `MissionRisk` — Assessed mission risk profile.
21. `MissionReason` — Structured reason code, summary, and category.
22. `MissionTimelineEntry` — Timestamped timeline record.
23. `MissionEvent` — Domain event record.
24. `MissionDecision` — Explainable AI decision record (`confidence_score`, `evidence_list`, `supporting_sensors`, `supporting_hazards`, `reason_codes`, `decision_timestamp`, `decision_version`, `decision_source`).
25. `MissionOutcome` — Terminal outcome classification.
26. `MissionGraph` — Acyclic mission dependency DAG.
27. `MissionDependency` — Directed dependency edge (`parent_mission_id` -> `child_mission_id`).
28. `MissionPlannerState` — Planner phase/state metadata.
29. `MissionExecutionState` — Execution tracking metadata.
30. `MissionHistory` — Immutable sequence of historical snapshots/entries.
31. `MissionRecorderMetadata` — Recorder header/metadata (`"FVMR"`).
32. `MissionReplayMetadata` — Replay cursor/bounds metadata.
- Additional support types: `MissionVersionSet`, `MissionInputSnapshot`.

## 4. Validation & Codec

- `MissionValidator`:
  - 3-color DFS DAG cycle detection (rejects cycles and self-loops).
  - Explainability enforcement (`MissionDecision` requires valid confidence, non-empty evidence/reasons).
  - Advisory enforcement (`MissionRecommendation::advisory_only` must be `true`).
- `MissionCodec`:
  - Binary `"FVMN"` framing with FNV-1a checksum verification (rejects truncated/tampered payloads).
  - JSON serialization/deserialization support.
