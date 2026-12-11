# Phase 4.4 Architecture — Fire & Smoke Rendering (`FireRenderer`)

## 1. Scope & Frozen Blueprint Alignment

Phase 4.4 implements the fire, smoke, thermal heatmap, ventilation airflow, fire barrier, flashover/backdraft warning, and multi-horizon prediction overlay renderer specified in [phase-4-architecture-freeze.md](../development/phase-4-architecture-freeze.md).

- **Layer Placement:** `shared/digital_twin` (`firevision::digital_twin`), depending strictly downward on `firevision::sensors`, `firevision::geometry`, `firevision::time`, and `firevision::core`.
- **Single Source of Truth:** All thermal/smoke/prediction/hazard state is pushed from Phase 3 engines (`FireBehaviourPredictor` via `sensors::IFirePredictionSink`, and `HazardEngine` via `sensors::IHazardEngineSink`). No independent fire simulation runs inside `FireRenderer`.

## 2. Public Interfaces & Data Model

Declared in [fire_renderer.hpp](../../shared/digital_twin/include/firevision/digital_twin/visualizers/fire_renderer.hpp) and implemented in [fire_renderer.cpp](../../shared/digital_twin/src/visualizers/fire_renderer.cpp):

- `RoomHeatGeometry`: Room polygonal boundary (`geometry::Point2D`), `room_id`, `floor_id`, `zone_id`, and `elevation_m` used to project per-room thermal and smoke layers cleanly at floor elevation.
- `FireBarrierVisual`: Barrier segment (`start`, `end`), `intact` state, and `heat_load_kw_m2` for rendering fire-rated compartment boundaries.
- `VentilationFlowVisual`: 3D airflow `origin` and `velocity_mps` vector for HVAC/draft visualization.
- `FireHeatmapCell`: Per-room fused thermal/smoke state (`temperature_k`, `smoke_density`, `heat_flux_kw_m2`, `burn_intensity`, `flashover_risk`, `backdraft_risk`, `flashover_alert`, `backdraft_alert`, `heat_color`, `smoke_color`).
- `FireSmokeRenderFrame`: Immutable frame snapshot containing `thermal_meshes`, `smoke_meshes`, `warning_beacons`, `spread_contour_lines`, `airflow_lines`, `barrier_lines`, and `labels`, plus summary counters (`affected_rooms`, `flashover_count`, `backdraft_count`). Copy constructor and copy assignment are implemented out-of-line for GCC 12 QNX `-Werror=alloc-size-larger-than` safety.
- `FireRenderer`: Single-owner, non-copyable (`FireRenderer(const FireRenderer&) = delete`) class implementing `sensors::IFirePredictionSink` and `sensors::IHazardEngineSink`.

## 3. Synchronization & Thread Safety

- Internal state (`room_geom_`, `barriers_`, `flows_`, `latest_prediction_`, `latest_hazard_`, `active_horizon_`, `floor_filter_`) is guarded by a single `mutable std::mutex mutex_{}`.
- `on_fire_prediction_updated` and `on_hazard_updated` acquire `mutex_` to swap in the latest Phase 3 snapshots, and `build_frame(now, anim_phase)` snapshots under `mutex_` and produces a self-contained `FireSmokeRenderFrame` value object.

## 4. Visualization & Horizon Rules

- Supports all four Phase 3 prediction horizons (`TenSeconds`, `ThirtySeconds`, `OneMinute`, `FiveMinutes`) via `set_horizon(...)` and optional floor isolation via `set_floor_filter(...)`.
- Thermal and smoke overlays remain translucent (`alpha <= 0.44f`) so underlying architectural geometry from Phases 4.1–4.2 remains visible.
- Flashover and backdraft risks emit distinct warning beacons and perimeter spread contours while preserving deterministic mesh/line ordering by room/element ID.
