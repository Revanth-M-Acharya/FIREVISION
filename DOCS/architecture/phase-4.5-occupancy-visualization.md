# Phase 4.5 Architecture — Occupancy Visualization (`OccupancyRenderer`)

## 1. Scope & Frozen Blueprint Alignment

Phase 4.5 implements the multi-role occupant, breadcrumb trail, predictive path, crowd congestion, and trapped/stalled alert renderer specified in [phase-4-architecture-freeze.md](../development/phase-4-architecture-freeze.md).

- **Layer Placement:** `shared/digital_twin` (`firevision::digital_twin`), depending downward on `firevision::sensors`, `firevision::geometry`, `firevision::time`, and `firevision::core`.
- **Single Source of Truth:** Subscribes directly to Phase 3.5 `OccupancyIntelligenceEngine` snapshots via `sensors::IOccupancyIntelligenceSink` (`on_occupancy_updated`).

## 2. Public Interfaces & Visual Features

Declared in [occupancy_renderer.hpp](../../shared/digital_twin/include/firevision/digital_twin/visualizers/occupancy_renderer.hpp) and implemented in [occupancy_renderer.cpp](../../shared/digital_twin/src/visualizers/occupancy_renderer.cpp):

- **All 8 Tracked Person Roles (`sensors::TrackedPersonRole`):** `People`, `Firefighter`, `Visitor`, `Disabled`, `Child`, `Patient`, `Security`, and `Maintenance` map 1-to-1 via `OccupancyRenderer::shape_for` to distinct `OccupantGlyphShape` variants (`StandardCircle`, `FirefighterShield`, `VisitorCapsule`, `DisabledWheelchair`, `ChildSmallDiamond`, `PatientStretcher`, `SecurityBadge`, `MaintenanceWrench`) and distinct role colors.
- **Breadcrumb Motion Trails (`kMaxBreadcrumbPointsPerTrack = 128`):** Bounded per-track `std::deque<geometry::Point3D>` ring buffer rendered as `historical_trail_lines`.
- **Predicted Trajectories (`10s` / `30s` / `60s`) & Destinations:** Multi-segment `predicted_path_lines` and `destination_lines` emitted with confidence-modulated opacity.
- **Groups, Crowd Density & Congestion Heatmaps:** Group totals scale glyph dimensions (`group_count > 1`), while `ZoneOccupancySnapshot` entries project translucent zone floor heatmaps (`alpha <= 0.40f`) and congestion flags (`CongestionZoneVisual`).
- **Trapped & Stalled Pulsing Halos:** Trapped or stalled occupants emit animated pulsing warning meshes (`trapped_halo_meshes`) and `[Trapped]` / `[Stalled]` annotations.
- **Filtering:** Supports optional floor filtering (`set_floor_filter`) and role filtering (`set_role_filter`).

## 3. Ownership & Thread Safety

- `OccupancyRenderer` is single-owner, non-copyable (`OccupancyRenderer(const OccupancyRenderer&) = delete`), guarding snapshots, room geometry, filters, and breadcrumb deques under `mutable std::mutex mutex_{}`.
- `OccupancyRenderFrame` copy constructor and copy assignment are implemented out-of-line for GCC 12 QNX `-Werror=alloc-size-larger-than` safety.
