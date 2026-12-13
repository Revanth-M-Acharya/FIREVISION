# Phase 6.3 — Firefighter Assignment Engine Architecture (`shared/mission/assignment/`)

- **Status:** Complete & Verified
- **Parent Architecture:** [Phase 6 Architecture Freeze](phase-6-architecture-freeze.md)

## 1. Delivered Files

- `shared/mission/include/firevision/mission/assignment/assignment_strategy.hpp`
- `shared/mission/include/firevision/mission/assignment/firefighter_assignment_engine.hpp`
- `shared/mission/src/assignment/assignment_strategy.cpp`
- `shared/mission/src/assignment/firefighter_assignment_engine.cpp`
- `shared/mission/include/firevision/mission/mission.hpp` (updated umbrella include)
- `shared/mission/CMakeLists.txt` (added Phase 6.3 translation units)
- `tests/unit/phase6_3_firefighter_assignment_test.cpp` (registered in `tests/unit/CMakeLists.txt`)

## 2. Responsibilities & Safety Constraints

- `IFirefighterAssignmentStrategy`: Abstract strategy hook (`evaluate_candidate`) enabling Phase 8 AI/ML responder matching while defaulting to `RuleBasedAssignmentStrategy`.
- `RuleBasedAssignmentStrategy`:
  - Enforces availability, SCBA unit health, PASS armed state, non-Mayday/non-Exiting mission status, biometric health thresholds (heart rate, core temperature, medical/critical alerts), anti-overload cap (`max_active_missions_per_responder`), SCBA pressure and air margin (`min_scba_margin_s`), equipment constraints (`require_thermal_imager`, `require_forcible_entry`), and target room `max_exposure_risk`.
  - Computes weighted suitability scores from SCBA margin, 3D distance, current workload, biometrics, and equipment readiness.
- `FirefighterAssignmentEngine`:
  - Single-owner, non-copyable, movable, RAII engine owning `std::unique_ptr<IFirefighterAssignmentStrategy>`.
  - Pairs distinct Primary, Backup, and `rit_capable` RIT standby responders (preserving a `rit_capable` candidate when selecting backup).
  - Balances responder workload across `assign_batch` without mutating caller inputs.
  - Emits explainable `MissionDecision` envelopes for both assigned and unassigned outcomes.
