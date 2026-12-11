# Phase 4.8 Architecture — Mission Command Dashboard (`DashboardModel`, `ExportManager`, `TwinGatewayService`)

## 1. Scope & Frozen Blueprint Alignment

Phase 4.8 implements the unified UI read-model (`DashboardModel`), SVG/JSON/GPU exporters (`ExportManager`), and QNX-side bounded IPC read-model bridge (`qnx/gateway/TwinGatewayService`) specified in [phase-4-architecture-freeze.md](../development/phase-4-architecture-freeze.md).

- **Layer Placement:**
  - `shared/digital_twin` (`firevision::digital_twin`): `DashboardModel` & `ExportManager`, depending downward only on `sensors`, `geometry`, `serialization`, `time`, and `core`.
  - `qnx/gateway` (`firevision::qnx_gateway` / `firevision_qnx_gateway`): Consumes `firevision_digital_twin` read models and mediates confirmed operator intents without exposing direct browser endpoints or core dispatch bypasses.

## 2. Public Interfaces & Safety Controls

- **3 UI Pages (`DashboardPage`) & All 17 Panels (`DashboardPanelId`):**
  - Supports `CommandCenter`, `BlackBox`, and `Guide` (tagging all panel badges `SIMULATED/` automatically in `Guide` mode or when `simulated_data` is set).
  - Maintains summary cards and docking slots (`DockPanelLayout`) for all 17 panels: `BuildingOverview`, `FloorSelector`, `LiveMap`, `SensorStatus`, `FirePrediction`, `Occupancy`, `FirefighterStatus`, `MissionStatus`, `IncidentTimeline`, `Alerts`, `SystemHealth`, `ResourceAllocation`, `Weather`, `Communications`, `AiRecommendations`, `MissionQueue`, `StatisticsKpis`.
- **Dark & Light Themes (`DashboardThemePalette`):** Dark matte default palette matching `#0B0F14` / `#12171F` / `#1B222C` tokens alongside daylight `Light` tokens, global text/floor/role filters (`DashboardFilter`), fullscreen panel focus, and saved operator bookmarks (`DashboardBookmark`).
- **Action Safety Guard (`request_operator_command` & `TwinGatewayService::submit_operator_intent`):**
  - Rejects all command intents when `active_page != CommandCenter` or `replay_active == true` (`blocked_read_only = true`).
  - Requires `operator_confirmed == true` and non-empty `operator_id` + `reason`, never executing commands autonomously.
- **Deterministic Exporters (`ExportManager`) & Bounded Gateway (`TwinGatewayService`):**
  - `ExportManager` generates SVG 2D floor projections (`export_svg_floor`), frame & dashboard JSON (`export_json_frame`, `export_json_dashboard`), and interleaved 10-float-stride GPU buffers (`export_gpu_buffers`).
  - `TwinGatewayService` buffers exported packets in a mutex-guarded bounded drop-oldest queue (`max_queue_depth`) with `dropped_packets()` telemetry.
