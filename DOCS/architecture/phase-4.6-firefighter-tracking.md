# Phase 4.6 Architecture — Firefighter Tracking (`FirefighterRenderer`)

## 1. Scope & Frozen Blueprint Alignment

Phase 4.6 implements the firefighter digital twin responder tracking, SCBA air tank bar, biometric/thermal alert, breadcrumb trail, mission vector, and egress ETA renderer specified in [phase-4-architecture-freeze.md](../development/phase-4-architecture-freeze.md).

- **Layer Placement:** `shared/digital_twin` (`firevision::digital_twin`), depending strictly downward on `firevision::sensors`, `firevision::geometry`, `firevision::time`, and `firevision::core`.
- **Single Source of Truth:** Subscribes directly to Phase 3.8 `FirefighterDigitalTwinEngine` snapshots via `sensors::IFirefighterTwinSink` (`on_firefighter_twin_updated`).

## 2. Public Interfaces & Visual Rules

Declared in [firefighter_renderer.hpp](../../shared/digital_twin/include/firevision/digital_twin/visualizers/firefighter_renderer.hpp) and implemented in [firefighter_renderer.cpp](../../shared/digital_twin/src/visualizers/firefighter_renderer.cpp):

- **Three-Tier Responder Alert Colors (`FirefighterAlertTier`):**
  - `Nominal`: High-contrast cyan badge (`palette::kSelectedCyan`).
  - `Warning`: Amber `#FFB300` (`palette::kWarning`) triggered by `low_air_alarm`, `recall_recommended`, elevated strain/heat stress, `TurnoutLimitWarning` / `ElevatedGearLoad`, or `Degraded` comms.
  - `Critical`: Flashing danger red `#E53935` (`palette::kDanger`) triggered by `mayday_active`, `pass_alarm_active`, `needs_rescue_rit`, `vibralert_critical`, `FlashoverCritical`, or `LostSignal` comms.
- **SCBA Air Bar Gauges:** Floating proportional SCBA tank mesh (`scba_bar_meshes`) transitions green (`palette::kSuccess`) -> amber (`palette::kWarning`) -> red (`palette::kDanger`) with remaining percentage and estimated minutes.
- **Warning Halos & HUD Readouts:** Emits `alert_halo_meshes` and formatted HUD tags (`HR`, `SCBA%`, remaining minutes, `ETA`, `[MAYDAY]`, `[PASS]`, `[RIT]`, `[LOW_AIR]`, `[RECALL]`).
- **Breadcrumb Ring Buffers (`kMaxBreadcrumbPointsPerFirefighter = 128`):** Fixed-capacity per-responder `std::deque<geometry::Point3D>` rendered as `breadcrumb_lines`.
- **Mission Vectors & Filters:** Renders `mission_lines` to registered room targets (`set_room_target_position`) and supports floor (`set_floor_filter`) and squad (`set_squad_filter`) filtering.

## 3. Ownership & Thread Safety

- `FirefighterRenderer` is single-owner, non-copyable (`FirefighterRenderer(const FirefighterRenderer&) = delete`), guarding snapshots, room targets, filters, and breadcrumb ring buffers under `mutable std::mutex mutex_{}`.
- `FirefighterRenderFrame` copy constructor and copy assignment are implemented out-of-line for GCC 12 QNX `-Werror=alloc-size-larger-than` safety.
