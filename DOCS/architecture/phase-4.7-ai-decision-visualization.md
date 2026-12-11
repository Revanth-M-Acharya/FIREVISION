# Phase 4.7 Architecture — AI Decision Visualization (`DecisionRenderer`)

## 1. Scope & Frozen Blueprint Alignment

Phase 4.7 implements the AI decision route ribbons, blocked corridor indicators, dynamic replan diff overlays, isolation actuator glyphs, tactical mission links, and command suggestion labels specified in [phase-4-architecture-freeze.md](../development/phase-4-architecture-freeze.md).

- **Layer Placement:** `shared/digital_twin` (`firevision::digital_twin`), depending downward on `firevision::sensors`, `firevision::geometry`, `firevision::time`, and `firevision::core`.
- **Single Source of Truth:** Subscribes directly to Phase 3.9 `AiDecisionEngine` (`sensors::IAiDecisionSink`) and Phase 3.7 `AiRiskEngine` (`sensors::IAiRiskAssessmentSink`).

## 2. Public Interfaces & Visual Rules

Declared in [decision_renderer.hpp](../../shared/digital_twin/include/firevision/digital_twin/visualizers/decision_renderer.hpp) and implemented in [decision_renderer.cpp](../../shared/digital_twin/src/visualizers/decision_renderer.cpp):

- **Route Differentiation (`best_route_lines`, `safe_route_lines`, `blocked_route_lines`):**
  - **Best Routes:** Primary blue (`palette::kPrimary`) ribbons.
  - **Safe Routes:** Emerald green (`palette::kEscapeGreen`) ribbons with safe exit shield beacons (`safe_shield_meshes`).
  - **Blocked Segments:** Crimson (`palette::kDanger`) lines with cross-hatched X bars, warning barrier meshes (`blocked_marker_meshes`), and `BLOCKED: <cause>` callouts.
- **Dynamic Replan Diff Overlays (`replan_diff_lines`, `replan_badge_meshes`):**
  - `on_decision_plan_updated` retains `previous_plan_` whenever route waypoints or evaluation statuses materially change (ignoring sequence/ID-only heartbeats), highlighting changed paths in pulsing amber (`palette::kWarning`).
- **Isolation Actuator Icons (`IsolationActuatorVisual`):**
  - Renders distinct actuator glyphs (`isolation_meshes`) and `ISOLATE:`/`OPEN:` labels for all 5 `IsolationActuatorKind` values (`FireDoor`, `HvacSmokeDamper`, `ElectricalBreaker`, `GasShutoffValve`, `WaterMainValve`).
- **Tactical Missions & Command Suggestions:**
  - Projects `mission_route_lines` for `DecisionMissionAssignment` entries and `CMD:` callout labels from `BuildingRiskAssessment::command_suggestions`.
- **Filtering:** Supports floor filtering (`set_floor_filter`) and per-profile visibility toggles (`set_layer_toggles`).

## 3. Ownership & Thread Safety

- `DecisionRenderer` is single-owner, non-copyable (`DecisionRenderer(const DecisionRenderer&) = delete`), guarding topology anchors, previous/latest plan snapshots, risk snapshot, and filters under `mutable std::mutex mutex_{}`.
- `DecisionRenderFrame` copy constructor and copy assignment are implemented out-of-line for GCC 12 QNX `-Werror=alloc-size-larger-than` safety.
