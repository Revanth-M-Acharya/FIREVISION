# Phase 4 — Digital Twin & Real-Time Visualization Architecture Freeze

**Document Status:** CANONICAL ARCHITECTURE FREEZE (PRE-IMPLEMENTATION)
**Target Platform:** QNX Neutrino SDP 8.0 (`qcc` / `q++`, C++17, CMake + Unix Makefiles) & QNX Momentics IDE
**Baseline Architecture Frozen:** Phases 0, 1, 1.5, 1.6, 2, 2.9, and 3 (`fe8feb1` on `main`)
**Verification Policy:** Zero source code is authorized in this document; implementation begins only after explicit approval of this freeze.

---

## Executive Architectural Summary

Phase 4 transforms FireVision's verified Phase 1–3 backend (`BuildingStateService`, `WorldStateManager`, and `firevision_sensors` Phases 3.1–3.9) into a **deterministic, QNX-native Digital Twin Engine, Command Dashboard Model, and Blackbox Replay System** under `shared/digital_twin/` (`firevision_digital_twin`) plus thin QNX service bridges (`qnx/building-state/` & `qnx/gateway/`).

Foundational invariants inherited from repository specifications:

1. **Single Source of Truth ([09-building-state-model.md](../09-building-state-model.md)):** `WorldStateManager` remains the sole authoritative materialized building state. Phase 4 never mutates safety state or bypasses MOC/human approval ([06-overall-system-architecture.md](../06-overall-system-architecture.md)).
2. **Epistemic Visual Safety ([09-building-state-model.md](../09-building-state-model.md)):** `Unknown`, `Stale`, `Conflicting`, or `Invalid` critical states must **never** render as safe/clear. Heat and smoke overlays must be translucent so geometry, room labels, exits, and routes remain legible at all times.
3. **Strict Layer Isolation ([dependency-graph.md](../architecture/dependency-graph.md)):** `Units -> Geometry -> Domain -> Shared -> Sensors -> Digital Twin -> QNX Services -> Gateway -> Frontend`. No circular dependencies or host-only GUI dependencies in QNX C++17 libraries.
4. **Single-Owner Thread Discipline ([thread-ownership.md](../architecture/thread-ownership.md)):** All stateful Phase 4 managers enforce `core::kIsSingleOwnerNonCopyable<T>` ([ownership.hpp](../../shared/core/include/firevision/core/ownership.hpp)), release locks before invoking callbacks, and expose immutable `RenderSnapshot` value copies across threads.

---

## 1. Complete Folder Structure

Existing directories are reused and extended without renaming or relocating Phase 1–3 modules:

```text
PROJECT_FIRE/
├── shared/
│   ├── units/                        # [Phase 1.6] Physical SI units (zero internal deps)
│   ├── geometry/                     # [Phase 1.6] Point2D/3D, Vector2D/3D, Polygon, BoundingBox
│   ├── domain/                       # [Phase 1.5] Canonical IDs & domain entities
│   ├── core/, config/, logger/, ...  # [Phase 1-1.5] Status, ownership, time, events, serialization, spatial
│   ├── sensors/                      # [Phase 3.1-3.9] Sensor framework, bus, fusion, fire, occupancy, hazard, risk, FF twin, decision
│   └── digital_twin/                 # [NEW Phase 4] firevision_digital_twin (C++17 QNX-native Digital Twin library)
│       ├── CMakeLists.txt
│       ├── README.md
│       ├── include/firevision/digital_twin/
│       │   ├── digital_twin.hpp              # Umbrella header exposing Phase 4 APIs
│       │   ├── digital_twin_types.hpp        # Common colors, RGBA, transform/vertex/draw primitives, epistemic styles
│       │   ├── scene/                        # [4.1-4.2] Scene graph nodes, hierarchy, bounds, selection IDs
│       │   │   ├── scene_graph.hpp
│       │   │   └── layer_manager.hpp
│       │   ├── rendering/                    # [4.1-4.7] Mesh builders, renderers, compositor, scheduler, snapshots
│       │   │   ├── mesh_builder.hpp
│       │   │   ├── building_renderer.hpp
│       │   │   ├── floor_renderer.hpp
│       │   │   ├── render_snapshot.hpp
│       │   │   └── render_scheduler.hpp
│       │   ├── camera/                       # [4.1] 3D/2D projection, 8 camera modes, interpolation, ray picking
│       │   │   └── camera_controller.hpp
│       │   ├── visualizers/                  # [4.3-4.7] Domain-specific visualizers fed by Phase 3 engines
│       │   │   ├── sensor_visualizer.hpp     # 4.3 Live 25-modality sensors
│       │   │   ├── fire_renderer.hpp         # 4.4 Fire spread, heatmaps, smoke plumes, 10s/30s/1m/5m overlays
│       │   │   ├── occupancy_renderer.hpp    # 4.5 Occupants, roles, trails, congestion, trapped alerts
│       │   │   ├── firefighter_renderer.hpp  # 4.6 SCBA, vitals, PASS/Mayday, thermal, ETA, mission lines
│       │   │   └── decision_renderer.hpp     # 4.7 Best/Safe/Blocked routes, isolation controls, replan diffs
│       │   ├── dashboard/                    # [4.8] Command Center, Black Box & Guide read-model + docking/filtering
│       │   │   └── dashboard_model.hpp
│       │   ├── blackbox/                     # [4.9] Append-only journal recorder & deterministic replay engine
│       │   │   ├── blackbox_recorder.hpp
│       │   │   ├── replay_player.hpp
│       │   │   └── replay_controller.hpp
│       │   └── serialization/                # [4.1-4.9] FVDT / FVBB binary codecs, SVG/JSON/GPU buffer exporters
│       │       ├── digital_twin_codec.hpp
│       │       └── export_manager.hpp
│       └── src/                              # Mirror subdirectories for C++17 compilation units
│           ├── scene/
│           ├── rendering/
│           ├── camera/
│           ├── visualizers/
│           ├── dashboard/
│           ├── blackbox/
│           └── serialization/
├── qnx/
│   ├── building-state/               # [Extended in 4.1 & 4.9] BsmDigitalTwinBridge & Blackbox delta hooks
│   │   ├── include/firevision/building_state/bsm_digital_twin_bridge.hpp
│   │   └── src/bsm_digital_twin_bridge.cpp
│   └── gateway/                      # [Extended in 4.8-4.9] QNX-side bounded IPC read-model projection service
│       ├── CMakeLists.txt
│       ├── include/firevision/qnx_gateway/twin_gateway_service.hpp
│       └── src/
├── gateway/                          # [Phase 0 boundary] Non-safety Python/FastAPI bridge consuming qnx/gateway streams
├── frontend/                         # [Phase 0 boundary] React/TypeScript operator shell per DOCS/13-ui-ux-specification.md
├── tests/unit/                       # Phase 4.1 - 4.10 verification targets (registered in tests/unit/CMakeLists.txt)
└── DOCS/
    ├── development/phase-4-architecture-freeze.md  # This canonical specification
    ├── architecture/phase-4.*-*.md                 # Per-subphase design docs
    └── verification/phase-4.*-completion.md        # Per-subphase verification reports
```

### Folder Rationale

- **`shared/digital_twin/`:** Houses all platform-independent C++17 Digital Twin geometry, rendering abstractions, camera math, visualizers, dashboard state, and Blackbox replay logic so both QNX services and host tests share one deterministic engine with zero GUI-toolkit coupling.
- **`scene/`, `camera/`, `rendering/`:** Cleanly separates hierarchical scene state (`SceneGraph`, `LayerManager`), projection/picking math (`CameraController`), and frame assembly (`MeshBuilder`, `BuildingRenderer`, `FloorRenderer`, `RenderScheduler`, `RenderSnapshot`).
- **`visualizers/`:** Isolates each Phase 3 intelligence projection (`SensorVisualizer`, `FireRenderer`, `OccupancyRenderer`, `FirefighterRenderer`, `DecisionRenderer`) so each subphase (4.3–4.7) compiles and tests independently.
- **`dashboard/` & `blackbox/`:** Keeps interactive command-center panel state (`DashboardModel`) strictly decoupled from read-only deterministic audit/replay (`BlackboxRecorder`, `ReplayPlayer`, `ReplayController`).
- **`serialization/`:** Centralizes checksummed binary protocols (`"FVDT"`, `"FVBB"`) and GPU/SVG/JSON exporters (`ExportManager`).
- **`qnx/building-state/` & `qnx/gateway/`:** Preserves existing service boundaries while feeding BSM/Phase 3 updates into the Digital Twin and publishing read models outward without exposing core QNX services directly to browsers.

---

## 2. Dependency Hierarchy

```mermaid
flowchart TB
  Units["shared/units"] --> Geom["shared/geometry"]
  Geom --> Dom["shared/domain"]
  Geom --> Spatial["shared/spatial"]
  Dom --> Shared["shared/{core,time,events,interfaces,validation,serialization,diagnostics,graph,state_machine}"]
  Spatial --> Shared
  Shared --> Sensors["shared/sensors (Phase 3.1-3.9)"]
  Sensors --> Twin["shared/digital_twin (Phase 4.1-4.9)"]
  Spatial --> Twin
  Twin --> BSM["qnx/building-state (WorldStateManager + BsmDigitalTwinBridge)"]
  Twin --> QnxGw["qnx/gateway (IPC Read-Model Bridge)"]
  BSM --> Svc["QNX Service Executables"]
  QnxGw --> Svc
  QnxGw -.->|"Authenticated Read-Only IPC/Stream"| ExtGw["gateway/ (Non-Safety API)"]
  ExtGw -.->|"WebSocket / REST Read Models"| WebUI["frontend/ (React/Three.js UI)"]
```

### Enforced Isolation Rules

1. `shared/digital_twin/` **may depend on:** `firevision_units`, `firevision_geometry`, `firevision_domain`, `firevision_spatial`, `firevision_graph`, `firevision_core`, `firevision_time`, `firevision_events`, `firevision_serialization`, `firevision_validation`, `firevision_diagnostics`, and `firevision_sensors`.
2. `shared/digital_twin/` **must NEVER depend on:** `qnx/*`, `gateway/*`, `frontend/*`, `simulation/*`, OpenGL/Vulkan/Qt, or host-only OS headers (`<windows.h>`, `<sys/epoll.h>`).
3. **Why `SynchronizationBridge` (`BsmDigitalTwinBridge`) lives in `qnx/building-state/` (or binds via abstract interfaces):** `qnx/building-state` already depends on `shared/sensors` and owns `WorldStateManager` + `StaticBuildingDigitalModel`. Placing `BsmDigitalTwinBridge` in `qnx/building-state/` (linking `firevision_digital_twin`) avoids reversing dependencies from `shared/` up into `qnx/building-state/`.
4. All isolation invariants remain checked by [verify-phase0.sh](../../tools/verify-phase0.sh) (`[2b/5]`).

---

## 3. Class Architecture

Every stateful manager below enforces `core::kIsSingleOwnerNonCopyable<T>` (`SingleOwnerMutexGuarded` or `ConcurrentLockFreeAtomic`) and returns immutable value snapshots across thread boundaries.

| Class | Module | Responsibilities | Ownership & Lifetime | Thread Model | Key Public API | Dependencies |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **`SceneGraph`** | `scene` | Hierarchical tree (`Building -> Floor -> Room -> Infra -> Entity -> Overlay`), dirty world-matrix propagation, AABB bounds, selection flags | Owned by `BuildingRenderer` (`unique_ptr` / member); nodes keyed by stable `SceneNodeId` | `SingleOwnerMutexGuarded` | `upsert_node()`, `remove_node()`, `mark_dirty()`, `update_world_transforms()`, `find_node()`, `nodes_in_layer()`, `select_node()` | `geometry`, `spatial`, `domain` |
| **`LayerManager`** | `scene` | Bitmask visibility, per-layer opacity (`[0,1]`), epistemic override rules, floor isolation filters | Owned by `BuildingRenderer` | `SingleOwnerMutexGuarded` | `set_layer_visible()`, `set_layer_opacity()`, `is_visible()`, `set_floor_filter()`, `state()` | `digital_twin_types` |
| **`MeshBuilder`** | `rendering` | Stateless deterministic indexed triangle-mesh + wireframe generator from static building geometry (slabs, walls, openings, stairs, elevators, routes) | Stateless utility / value factory | `ImmutableValue` (reentrant pure functions) | `build_floor_slab()`, `build_room_extrusion()`, `build_wall_with_openings()`, `build_staircase()`, `build_elevator_shaft()`, `build_polyline_ribbon()` | `geometry`, `units`, `digital_twin_types` |
| **`CameraController`** | `camera` | View/projection `Mat4x4`, 8 camera modes, zoom/pan/orbit, explosion floor gap, Z-section clip plane, smooth interpolation, screen->world ray cast | Owned by host/UI session or `RenderScheduler` | `SingleOwnerMutexGuarded` | `set_mode()`, `set_target()`, `orbit()`, `pan()`, `zoom()`, `set_explosion_factor()`, `set_section_height()`, `follow_entity()`, `step_animation(dt_s)`, `screen_ray()`, `matrices()` | `geometry`, `digital_twin_types` |
| **`BuildingRenderer`** | `rendering` | Coordinates full building `SceneGraph`, `MeshBuilder`, `LayerManager`, ray-AABB/triangle object picking, dirty-region tracking, and base `RenderSnapshot` generation | Single owner (`DigitalTwinHost` / `qnx/gateway`) | `SingleOwnerMutexGuarded` | `load_building()`, `sync_dynamic_frame()`, `pick_ray()`, `pick_screen()`, `render_frame(camera, dt_s)`, `latest_snapshot()` | `SceneGraph`, `MeshBuilder`, `LayerManager`, `CameraController`, `spatial` |
| **`FloorRenderer`** | `rendering` | Per-floor tactical 2D/3D plate builder: room labels, metric snap grid, nav graph edges, stair portals, door/window states, epistemic coloring | Owned by `BuildingRenderer` or standalone floor view | `SingleOwnerMutexGuarded` | `set_active_floor()`, `build_floor_layer()`, `set_grid_spacing()`, `set_transparency()`, `floor_pick()` | `SceneGraph`, `MeshBuilder`, `spatial` |
| **`RenderScheduler`** | `rendering` | Fixed-step/vsync 60 FPS (`16.67 ms`) frame pacing, dirty-flag coalescing, frame-drop telemetry, background render dispatch | Single owner (`DigitalTwinRuntime`); joins worker thread on `~RenderScheduler()` | `SingleOwnerMutexGuarded` + dedicated worker thread | `start()`, `stop()`, `request_redraw()`, `register_frame_sink()`, `metrics()` | `BuildingRenderer`, `CameraController`, `time` |
| **`RenderSnapshot`** | `rendering` | Immutable self-contained frame output: draw batches (triangle meshes, lines, glyphs, labels), active heat/smoke fields, camera matrices, `bsm_version`, `timeline_ns`, epistemic flags | Shared via `std::shared_ptr<const RenderSnapshot>` | `ImmutableValue` (read-only lock-free across consumers) | `frame_id`, `bsm_version`, `meshes`, `lines`, `glyphs`, `labels`, `overlays`, `stats`, `schema_version()` | `serialization`, `digital_twin_types` |
| **`SensorVisualizer`** | `visualizers` | Converts all 25 `UniversalSensorType` descriptors/samples into glyphs, status rings, battery/confidence/RSSI badges, blinking alarm phases, offline indicators | Subscribes to `ISensorBusSubscriber`; owned by Digital Twin coordinator | `SingleOwnerMutexGuarded` | `on_sensor_event()`, `upsert_sensor()`, `build_visuals(now, blink_phase)` | `sensors` (3.1–3.2) |
| **`FireRenderer`** | `visualizers` | Converts `FirePredictionResult` (`10s/30s/1m/5m`) + `BuildingHazardSnapshot` into translucent heatmaps, smoke density grids, airflow arrows, flashover/backdraft beacons | Subscribes to `IFirePredictionSink` & `IHazardEngineSink` | `SingleOwnerMutexGuarded` | `on_fire_prediction_updated()`, `on_hazard_updated()`, `set_horizon()`, `build_fire_smoke_overlays()` | `sensors` (3.4, 3.6) |
| **`OccupancyRenderer`** | `visualizers` | Converts `OccupancyIntelligenceSnapshot` into role glyphs (8 roles), motion trails, `10s/30s/60s` paths, crowd density/congestion heat, trapped halos | Subscribes to `IOccupancyIntelligenceSink` | `SingleOwnerMutexGuarded` | `on_occupancy_updated()`, `build_occupancy_visuals()` | `sensors` (3.5) |
| **`FirefighterRenderer`** | `visualizers` | Converts `SquadDigitalTwinSnapshot` into firefighter markers, breadcrumbs, SCBA gauges, vitals, PASS/Mayday alerts, thermal zones, mission vectors, exit ETA | Subscribes to `IFirefighterTwinSink` | `SingleOwnerMutexGuarded` | `on_firefighter_twin_updated()`, `build_firefighter_visuals()` | `sensors` (3.8) |
| **`DecisionRenderer`** | `visualizers` | Converts `BuildingDecisionPlan` into Best/Safe/Blocked route ribbons, isolation actuator icons (`FireDoor`/`HVAC`/`Gas`/`Electrical`), mission links, replan diff highlights | Subscribes to `IAiDecisionSink` & `IAiRiskAssessmentSink` | `SingleOwnerMutexGuarded` | `on_decision_plan_updated()`, `on_risk_assessed()`, `build_decision_visuals()` | `sensors` (3.7, 3.9) |
| **`DashboardModel`** | `dashboard` | Manages 17 Command Center/Black Box/Guide panel view-models, docking layout tree, search query, active filters, bookmarks, Dark/Light theme, fullscreen panel | Single owner (`DigitalTwinHost` / `qnx/gateway`) | `SingleOwnerMutexGuarded` | `update_from_state()`, `set_page()`, `set_theme()`, `dock_panel()`, `add_bookmark()`, `set_search_filter()`, `snapshot()` | `sensors`, `digital_twin_types` |
| **`BlackboxRecorder`** | `blackbox` | Append-only journal capturing raw sensors, BSM deltas, Phase 3 snapshots, decisions, alarms, system health + periodic keyframes with hash chain | Single owner (`BlackboxService` / host) | `SingleOwnerMutexGuarded` | `record_frame()`, `record_event()`, `add_bookmark()`, `flush()`, `verify_integrity()`, `export_journal()` | `serialization`, `sensors`, `time` |
| **`ReplayPlayer`** | `blackbox` | Loads `"FVBB"` journals, reconstructs exact `RecordedFrame` at arbitrary timestamp via nearest keyframe + delta fast-forward, strictly read-only | Owned by `ReplayController` | `SingleOwnerMutexGuarded` | `load_journal()`, `frame_at(ts_ns)`, `step_frames(delta)`, `bookmarks()`, `total_duration()` | `BlackboxRecorder`, `digital_twin_codec` |
| **`ReplayController`** | `blackbox` | Drives playback state (`Paused`, `Playing`, `FastForward`, `SlowMotion`, `Reverse`), integrates `time::ReplayClock`, synchronizes Twin + Dashboard in read-only mode | Single owner (`DigitalTwinHost`) | `SingleOwnerMutexGuarded` | `play()`, `pause()`, `seek(ts_ns)`, `set_rate(rate)`, `step_forward()`, `step_backward()`, `tick(wall_dt)`, `is_read_only() == true` | `ReplayPlayer`, `time::ReplayClock` |
| **`SynchronizationBridge`** | `qnx/building-state` | `BsmDigitalTwinBridge`: observes `WorldStateManager` + Phase 3 outputs, aligns versions monotonically, detects version gaps, pushes atomic updates to `BuildingRenderer` & `BlackboxRecorder` | Single owner in `BuildingStateService` / host | `SingleOwnerMutexGuarded` (never holds BSM lock during Twin lock) | `sync_now()`, `seed_static_building()`, `last_synced_version()`, `resync_count()`, `sync_latency_metrics()` | `building-state`, `digital_twin`, `sensors` |
| **`DigitalTwinCodec`** & **`ExportManager`** | `serialization` | Encodes/decodes `"FVDT"` scene frames & `"FVBB"` Blackbox journals with FNV-1a checksums; exports GPU vertex/index buffers, SVG 2D floor plans, and JSON snapshots | Stateless utility (`DigitalTwinCodec`) + `SingleOwnerMutexGuarded` exporter (`ExportManager`) | Reentrant / `SingleOwnerMutexGuarded` | `serialize_scene()`, `deserialize_scene()`, `serialize_journal()`, `export_svg_floor()`, `export_json_frame()` | `serialization`, `RenderSnapshot` |

---

## 4. End-to-End Data Flow

```mermaid
flowchart LR
  S["Phase 3.1<br/>UniversalSensorManager"] -->|"SensorEvent"| Bus["Phase 3.2<br/>SensorEventBus"]
  Bus --> Fus["Phase 3.3<br/>SensorFusionEngine"]
  Bus --> Occ["Phase 3.5<br/>OccupancyEngine"]
  Fus --> Pred["Phase 3.4<br/>FireBehaviourPredictor"]
  Fus & Pred & Occ --> Haz["Phase 3.6<br/>HazardEngine"]
  Haz --> Risk["Phase 3.7<br/>AiRiskEngine"]
  Haz & Occ --> FF["Phase 3.8<br/>FirefighterTwinEngine"]
  Risk & Haz & Pred & Occ & FF --> Dec["Phase 3.9<br/>AiDecisionEngine"]
  Fus & Pred & Occ & Haz & FF & Dec --> BSM["Phase 2<br/>WorldStateManager (BSM)"]
  BSM -->|"WorldStateSnapshot / Delta"| Sync["Phase 4<br/>BsmDigitalTwinBridge"]
  Sync --> Twin["Phase 4.1-4.8<br/>BuildingRenderer + Visualizers + DashboardModel"]
  Sync --> BB["Phase 4.9<br/>BlackboxRecorder (FVBB)"]
  BB -.->|"Read-Only Replay"| Twin
  Twin -->|"Immutable RenderSnapshot + DashboardSnapshot"| QnxGw["qnx/gateway (IPC)"]
  QnxGw -->|"Authenticated Read Model"| PyGw["gateway/ (FastAPI)"]
  PyGw -->|"WebSocket / REST"| FE["frontend/ (Command Center / Black Box / Guide)"]
```

1. **Ingress & Intelligence (Phases 3.1–3.9):** Sensors publish events onto `SensorEventBus`; fusion, prediction, occupancy, hazard, risk, firefighter twin, and decision engines produce versioned assessments.
2. **State Authority (Phase 2):** BSM bridges synchronize validated static/dynamic/environmental changes into `WorldStateManager`, bumping `bsm_version`.
3. **Digital Twin Synchronization (Phase 4 Sync):** `BsmDigitalTwinBridge` detects `bsm_version` increments (or gaps -> full resync), updates `BuildingRenderer`, domain visualizers (`4.3`–`4.7`), and `DashboardModel` (`4.8`), and appends a frame record to `BlackboxRecorder` (`4.9`).
4. **Render & Export (`4.1`–`4.8`):** `RenderScheduler` coalesces dirty flags at 60 FPS, rebuilds only dirty layers/transforms, emits an immutable `RenderSnapshot`, and pushes projections through `qnx/gateway/` -> `gateway/` -> `frontend/`.
5. **Replay Isolation (`4.9`):** Switching `DashboardModel` to Black Box mode disconnects live feed mutations from the viewport and drives `BuildingRenderer` + visualizers strictly from `ReplayController` (`is_read_only() == true`).

---

## 5. Rendering Pipeline & Frame Lifecycle

```mermaid
sequenceDiagram
  participant Sync as BsmDigitalTwinBridge
  participant Rend as BuildingRenderer
  participant Sched as RenderScheduler
  participant Cam as CameraController
  participant Viz as Visualizers (4.3-4.7)
  participant Out as RenderSnapshot (Atomic Swap)

  Sync->>Rend: push_state_delta(bsm_version, dirty_mask)
  Sched->>Cam: step_animation(dt_s)
  Sched->>Rend: begin_frame(now_ns, dirty_mask)
  alt Static map_revision changed
    Rend->>Rend: rebuild Static Building/Floor Meshes
  else Dynamic delta only
    Rend->>Rend: update dirty door/zone colors & local transforms
  end
  Rend->>Viz: build_overlays(active_floor, camera, blink_phase, horizon)
  Viz-->>Rend: DrawBatches (Sensors, Fire/Smoke, Occupants, FF, Routes)
  Rend->>Rend: compose_layers(LayerManager) + epistemic safety checks
  Rend-->>Out: publish std::shared_ptr<const RenderSnapshot>
```

- **Dirty Region & Incremental Updates:** Each `SceneNode` tracks a `DirtyFlags` bitmask (`None`, `Geometry`, `Transform`, `Material`, `Visibility`, `Bounds`). Static meshes (`Floor`, `Room`, `Wall`, `Stair`) rebuild **only** when `map_revision` changes (`O(1)` no-op during normal 60 FPS frames). Dynamic frames touch only modified doors, thermal cells, moving entity transforms, and active route ribbons.
- **Layer Composition Order (Back-to-Front / Z-Sorted):**
  1. Floor Grid & Structural Base (`Rooms`, `Walls`, `Stairs`, `Elevators`)
  2. Infrastructure Portals (`Doors`, `Windows`, `Exits`, `Refuge`)
  3. Translucent Fire / Smoke / Hazard Heatmaps (`alpha <= 0.45` so geometry stays visible)
  4. AI Decision Routes & Isolation Glyphs (`Best`, `Safe`, `Blocked` corridors)
  5. Live Sensors (`25` types), Occupants (`8` roles + trails), Firefighters (SCBA/breadcrumbs/Mayday halos)
  6. Crisp Screen-Space / Billboarded Room Labels, Epistemic (`UNKNOWN`/`STALE`/`SIMULATED`) Badges & Selection Outlines.
- **GPU Readiness & Renderer Abstraction:** `RenderSnapshot` outputs flat, packed vertex buffers (`x, y, z, nx, ny, nz, r, g, b, a, entity_id`), index buffers (`uint32_t`), line-segment buffers, and 2D/3D vector draw commands — consumable by headless QNX tests, SVG exporters, OpenGL ES/Vulkan/QNX Screen, or WebGL (`Three.js`) without changing engine logic.

---

## 6. Synchronization Architecture

- **Monotonic BSM Versioning:** `BsmDigitalTwinBridge` records `last_bsm_version_` and `last_map_revision_`. If `incoming.bsm_version <= last_bsm_version_`, duplicate updates are ignored idempotently; if `incoming.bsm_version == last_bsm_version_ + 1`, incremental deltas (`DeltaEngine`) patch affected entities; if `incoming.bsm_version > last_bsm_version_ + 1` (gap detected), the bridge automatically triggers a full `WorldStateSnapshot` resync and flags `sync_degraded = false` once reconciled.
- **Atomic Snapshot Swaps:** Consumers (`RenderScheduler`, `qnx/gateway`, `DashboardModel`) never read mutable scene arrays while they are being mutated. `BuildingRenderer` publishes an immutable `std::shared_ptr<const RenderSnapshot>` via `std::atomic_store` / mutex-guarded pointer swap, guaranteeing frame-consistent geometry, overlays, and metadata (`bsm_version` matches every entity in that frame).
- **Conflict & Staleness Handling:** If BSM marks `degraded == true` or a sensor/zone is `Stale` or `Conflicting`, `LayerManager` / `DashboardModel` preserves the condition indicator and prohibits green/"clear" styling until fresh validated evidence arrives.
- **Replay vs Live Switch:** `ReplayController` owns a dedicated `ReplaySnapshot` channel; when `active_mode == Replay`, `BsmDigitalTwinBridge` continues buffering/recording live Blackbox frames in the background without overwriting the operator's scrubbed replay viewport.

---

## 7. Thread Architecture

| Thread | Owner | Responsibility | Synchronization & Lock Rules |
| :--- | :--- | :--- | :--- |
| **Sensor & Bus Thread(s)** | `SensorEventBus` / Producers | Ingest sensor packets, dispatch to Phases 3.3–3.9 | `SensorEventBus` releases internal locks prior to subscriber callbacks |
| **BSM Sync Thread** | `BsmDigitalTwinBridge` | Pull/receive BSM snapshots/deltas + Phase 3 outputs, align versions, feed `BuildingRenderer` & `BlackboxRecorder` | Acquires `WorldStateManager` snapshot (returns value copy), releases BSM lock, then updates Twin & Blackbox (`L_sync -> L_twin`, never `L_twin -> L_bsm`) |
| **Render Scheduler Thread** | `RenderScheduler` | Pace 60 FPS ticks (`std::chrono::steady_clock`), step `CameraController` interpolation, build & publish `RenderSnapshot` | Locks `BuildingRenderer::mutex_` briefly to assemble frame, unlocks before notifying frame sinks |
| **Frame Encoder / Export Thread** | `ExportManager` / `qnx/gateway` | Serialize `"FVDT"` / JSON / SVG frames from immutable `RenderSnapshot` | Zero locks on `RenderSnapshot` (immutable `const`); leaf `mutex_` only on transport ring buffer |
| **Replay Thread** | `ReplayController` | Advance `ReplayClock` ticks during playback and emit historical `RenderSnapshot` | Leaf `mutex_`, isolated from live MOC dispatch paths |
| **Gateway IPC Thread** | `qnx/gateway` | Serve bounded QNX Neutrino IPC / socket read-model queries & push subscriptions to `gateway/` | Bounded queue with backpressure/drop-oldest metrics; read-only |

### Acyclic Lock Order (Zero Deadlocks)

`BsmDigitalTwinBridge::sync_mutex_` -> (`WorldStateManager::mutex_` acquired & released sequentially) -> `BuildingRenderer::mutex_` -> `SceneGraph` / `LayerManager` leaf state. `BlackboxRecorder::mutex_` is strictly a leaf lock. No thread ever holds two subsystem locks across callbacks.

---

## 8. Memory Ownership

- **Single-Owner Managers (`core::kIsSingleOwnerNonCopyable`):** `BuildingRenderer`, `FloorRenderer`, `SceneGraph`, `LayerManager`, `CameraController`, `RenderScheduler`, `SensorVisualizer`, `FireRenderer`, `OccupancyRenderer`, `FirefighterRenderer`, `DecisionRenderer`, `DashboardModel`, `BlackboxRecorder`, `ReplayPlayer`, `ReplayController`, `SynchronizationBridge`, `ExportManager`.
- **Immutable Value Snapshots:** `RenderSnapshot`, `DashboardSnapshot`, and `RecordedFrame` contain value-semantic vectors with out-of-line copy constructors/assignments in `.cpp` (preventing GCC 12 `-Werror=alloc-size-larger-than` false positives).
- **Bounded Caches & Ring Buffers:**
  - `BlackboxRecorder` caps in-memory un-flushed ring buffers (`max_memory_frames`, e.g., `4096` frames) before rolling to disk segments.
  - Breadcrumb trails (`OccupancyRenderer`, `FirefighterRenderer`) use fixed-capacity ring buffers (`<= 128` points/entity).
  - Mesh caches reuse static floor buffers across frames unless `map_revision` increments.
- **RAII Everywhere:** Scoped sink handles (`ScopedFrameSink`, `ScopedReplaySink`), zero raw `new`/`delete`, deterministic teardown joins worker threads in destructors.

---

## 9. Serialization & Export Contracts

| Format | Magic / Header | Version | Checksum | Purpose & Compatibility |
| :--- | :--- | :--- | :--- | :--- |
| **`"FVDT"` (Scene / Render Frame)** | `0x46564454U` | `1.0.0` (`serialization::ContractVersion`) | Trailer 64-bit FNV-1a | Deterministic binary `RenderSnapshot` (camera, `bsm_version`, mesh/line/glyph batches, overlays) for QNX IPC & tests |
| **`"FVBB"` (Blackbox Journal)** | `0x46564242U` | `1.0.0` (`serialization::ContractVersion`) | Per-record FNV-1a + previous-record chain hash (`AuditEvent` integrity) | Durable append-only timeline storage with periodic I-frame keyframes + delta records |
| **GPU-Ready Buffer Export** | `FVVB` / JSON descriptor | `1.0.0` | Frame sequence + `bsm_version` | Packed `float32` interleaved vertex (`pos+normal+rgba`) & `uint32` index streams for WebGL / QNX Screen |
| **SVG / JSON Dashboard Export** | RFC 3339 timestamps | `1.0.0` | Exporter metadata + provenance | Crisp 2D floor vector export + JSON command-center/Blackbox audit bundle |

- **Compression Strategy:** `"FVBB"` supports optional delta-encoded keyframes (only changed dynamic entities between keyframes) and deterministic RLE over dense 2D thermal/smoke heatmap grids with zero external compression library dependency.
- **Forward Compatibility:** Every block carries explicit byte length and `ContractVersion`; unknown trailing minor-version optional fields are skipped safely, while major-version mismatches fail closed with explicit `core::Status`.

---

## 10. Camera Architecture

`CameraController` computes right-handed Z-up world coordinates (`+X` East, `+Y` North, `+Z` Elevation in meters, matching `geometry::Point3D`):

- **8 Camera Modes:**
  1. `TopView`: Orthographic nadir (`pitch = -90 deg`, `yaw = 0 deg`), default fit-to-floor (`2D Tactical Floor` view).
  2. `Isometric3D`: Canonical `yaw = 45 deg`, `pitch = -35.264 deg` architectural view.
  3. `Perspective`: Standard FOV (`45–60 deg`) 3D orbit/fly view.
  4. `Orthographic`: Parallel-projection 3D view without perspective foreshortening.
  5. `ExplodedView`: Isometric/Perspective view applying vertical floor separation `z_offset(floor_i) = i * explosion_gap_m` cleanly in node transforms without altering BSM coordinates.
  6. `SectionView`: Activates horizontal clip plane `z <= section_height_m` slicing ceilings/upper walls cleanly to expose interior corridors.
  7. `FreeCamera`: Unconstrained 6-DOF yaw/pitch/dolly/pan navigation.
  8. `TrackingCamera`: Locks look-at target smoothly onto a moving `FirefighterId`, `Occupant` track ID, or `RoomId`.
- **Smooth Interpolation:** Exponential damping (`1 - exp(-lambda * dt_s)`) interpolates eye, target, FOV, explosion gap, and section height; respects `reduced_motion` flag (instant snap when true per [13-ui-ux-specification.md](../13-ui-ux-specification.md)).
- **Ray Picking:** Unprojects normalized viewport `(ndc_x, ndc_y)` via `inv(Projection * View)` to `(origin, dir)` ray, intersecting exploded/clipped node AABBs and triangles.

---

## 11. Scene Graph Hierarchy

```mermaid
flowchart TD
  Root["SceneRoot (World Frame)"] --> Bldg["BuildingNode (building_id, map_revision, bsm_version)"]
  Bldg --> F0["FloorNode[0..N] (floor_id, elevation_m, explosion_offset_m)"]
  F0 --> Rooms["RoomNode (room_id, zone_id, AABB, epistemic)"]
  F0 --> Corrs["CorridorNode (corridor_id, centerline)"]
  F0 --> Infra["InfraGroup (Doors, Windows, Stairs, Elevators, Exits)"]
  Rooms --> Walls["WallMesh / FloorMesh / CeilingMesh (section-clippable)"]
  Rooms --> Sens["SensorNode (sensor_id, 25 types, health, alarm_pulse)"]
  Rooms --> Occ["OccupantNode (track_id, 8 roles, trail, predicted_path)"]
  Rooms --> FF["FirefighterNode (ff_id, SCBA, vitals, PASS/Mayday, ETA)"]
  Bldg --> Ov["OverlayGroup (Non-Geometry-Obscuring Translucent Layers)"]
  Ov --> FireOv["Fire & Smoke Grid (10s/30s/1m/5m heat, smoke, airflow)"]
  Ov --> HazOv["Hazard Overlay (13 room scores)"]
  Ov --> DecOv["AI Decision Overlay (Best/Safe/Blocked routes, Isolation actuators, Missions)"]
```

- Every node stores: `node_id`, `parent_id`, `EntityRef{kind, domain_id}`, `local_transform` (`Mat4x4`), `world_transform`, `local_bounds` (`spatial::BoundingVolume`), `layer` (`TwinLayer`), `epistemic_label`, `visible`, and `selected`.

---

## 12. Visualization Rules & Color System

Aligned strictly with [13-ui-ux-specification.md](../13-ui-ux-specification.md) and [09-building-state-model.md](../09-building-state-model.md):

- **Matte Command Palette:** Background `#0B0F14`, Panel `#12171F`, Secondary `#1B222C`, Primary `#1976D2`, Danger `#E53935`, Warning `#FFB300`, Success `#43A047`, Text `#F5F5F5`, Muted `#A9B2BD`, Unknown/Stale `#78909C` (hatched/badge-labeled).
- **Translucent Overlays (Max Alpha Caps):** Thermal heatmaps (`alpha <= 0.40`), smoke plumes (`alpha <= 0.45`), hazard zone tints (`alpha <= 0.30`). Walls, room boundaries, labels, exits, and route ribbons render **above** or outlined cleanly around overlays.
- **Safety Epistemic Rules:**
  - `Unknown` / `Stale` / `Conflicting` / `Invalid` critical states render with amber/slate caution stripes + explicit text tag (`STALE`, `UNKNOWN`, `CONFLICT`) — **never** `#43A047` green.
  - `Simulated` data always displays a high-visibility `SIMULATED` badge on entity tooltips and shell banner.
- **Domain Symbology:**
  - **Fire & Smoke (`4.4`):** Blackbody/amber-red heat ramp (`293K -> 900K+`), volumetric/grid smoke attenuation, dashed `10s`/`30s`/`1m`/`5m` forecast contours, pulsing flashover/backdraft beacons.
  - **Occupants (`4.5`):** Role-distinct shapes (standard, wheelchair/disabled, child, stretcher/patient, security, maintenance, visitor) + trapped/stalled pulsing ring.
  - **Firefighters (`4.6`):** High-contrast cyan/blue squad badges transitioning to `#FFB300` (low air / turnout warning) or flashing `#E53935` (PASS / Mayday / critical SCBA).
  - **Routes (`4.7`):** `Best` (primary blue dashed/solid), `Safest` (emerald solid with shield marker), `Blocked` (crimson cross-hatched + cause icon), `Dynamic Replan` (amber highlight badge on newly changed segments).
- **Animations:** Functional transitions only (floor selection, camera fit/explosion, alarm/Mayday blink phase, replay scrubbing) with `reduced_motion` support.

---

## 13. Dashboard Architecture

`DashboardModel` exposes unified, role-aware read-models for the **3 UI Pages** defined in [13-ui-ux-specification.md](../13-ui-ux-specification.md):

1. **Page 1 — Command Center:** Synchronized `3D Exploded Building` + `2D Tactical Floor` + `Mission/Timeline` rail and lower panels:
   - All **17 Panels** managed as typed panel models: `BuildingOverview`, `FloorSelector`, `LiveMap`, `SensorStatus`, `FirePrediction`, `Occupancy`, `FirefighterStatus`, `MissionStatus`, `IncidentTimeline`, `Alerts`, `SystemHealth`, `ResourceAllocation`, `Weather`, `Communications`, `AiRecommendations`, `MissionQueue`, `StatisticsKpis`.
   - **Layout & UX State:** Resizable/dockable split tree (`DockNode` left/right/bottom/tabbed), fullscreen focus panel ID, global text search + floor/severity/role filter predicate, saved operator bookmarks, and Dark/Light theme tokens (`Dark` matte default).
   - **Action Safety:** Approval/override commands construct validated intent requests forwarded back through `qnx/gateway` -> `MOC` with mandatory operator confirmation & reason; UI never executes autonomous dispatch.
2. **Page 2 — Black Box:** Read-only timeline scrubber, search/filter across event kinds/actors/versions, BSM & DMG version inspector, bookmark jump list, snapshot diff viewer, and signed export dialog.
3. **Page 3 — Guide:** Interactive incident walkthrough & system documentation descriptors clearly tagged `SIMULATED`.

---

## 14. Blackbox Architecture

```mermaid
stateDiagram-v2
  [*] --> Idle
  Idle --> Recording : start_recording(building_id)
  Recording --> Recording : append DeltaFrame / Event + FNV-1a chain
  Recording --> Idle : stop_and_flush()
  Idle --> ReplayPaused : load_journal()
  ReplayPaused --> ReplayPlaying : play(rate >= 0.25x..8x)
  ReplayPaused --> ReplayReverse : play(rate < 0)
  ReplayPlaying --> ReplayPaused : pause() / end_of_journal
  ReplayReverse --> ReplayPaused : pause() / start_of_journal
  ReplayPaused --> ReplayPaused : seek(ts_ns) / step_forward() / step_backward()
```

- **Journal Structure (`"FVBB"`):** Sequential `BlackboxRecord` blocks chaining `prev_hash -> record_hash` (FNV-1a 64-bit) with periodic full `Keyframe` snapshots (every `N = 60` frames or `5 s`) followed by compact delta frames containing only changed sensor/dynamic/intelligence records.
- **Deterministic Seek & Reverse:** Seeking to any `timestamp_ns` locates the preceding `Keyframe` via binary search in `O(log K)` and replays deltas deterministically forward to exact `timestamp_ns` (`< 5 ms` seek latency). Step forward/backward moves frame-by-frame cleanly.
- **Strict Read-Only Guarantee:** `ReplayController::is_read_only()` is `constexpr true`; replay binds to a separate `SceneGraph` / `DashboardModel` projection and never touches `WorldStateManager` or dispatch adapters.

---

## 15. Performance Budgets

| Metric / Scale Target | Hard Budget | Engineering Enforcement |
| :--- | :--- | :--- |
| **Entity Capacity** | `>= 1,000` sensors, `>= 500` occupants, `>= 100` firefighters, `<= 100` floors, `<= 5,000` rooms | Flat contiguous `std::vector` draw batches + spatial index (`KDTree`/`Octree`/`Grid`) culling |
| **Rendering Frame Rate** | `>= 60 FPS` (`<= 16.67 ms` per frame end-to-end) | Static mesh caching on `map_revision`; incremental dirty updates; `<= 2 ms` target CPU assembly |
| **BSM -> Digital Twin Sync Latency** | `< 50 ms` end-to-end (`< 5 ms` target internal bridge) | Sequential snapshot swap, zero blocking disk I/O on sync/render threads |
| **Memory Footprint** | `< 500 MB` RAM total (target `< 150 MB` at max scale) | Bounded ring buffers, shared static geometry, no unbounded history leaks |
| **Gateway / Network Bandwidth** | `< 20 MB/s` peak, `< 5 MB/s` steady delta stream | `"FVDT"` delta-only frames when static geometry unchanged; throttled telemetry cadence |

---

## 16. Verification Strategy

Every Phase 4 subphase (4.1–4.10) follows the same mandatory verification gate established in Phase 3:

1. **Unit Tests (`tests/unit/phase4_*_test.cpp`):** Geometry/mesh math, camera projection & ray picking, layer masks, epistemic rules, visualizer state mapping, dashboard layout/filtering, and Blackbox codecs.
2. **Integration Tests:** Full live wiring `WorldStateManager + Phase 3.1–3.9 -> BsmDigitalTwinBridge -> BuildingRenderer -> RenderSnapshot -> DashboardModel -> BlackboxRecorder -> ReplayController`.
3. **Performance & Stress Tests:** Benchmark `1,000+` sensors, `500` occupants, `100` firefighters, `100` floors / `5,000` rooms verifying `<= 16.67 ms` (`60 FPS`) frame time, `< 50 ms` sync latency, and `< 500 MB` peak RSS.
4. **Determinism & Replay Verification:** Verify identical inputs produce byte-identical `"FVDT"` frames and `"FVBB"` replay produces bit-exact `RenderSnapshot` state at every seek point.
5. **Memory & Concurrency Audits:** Strict C++17 (`-O2 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror`), C++20 `ASan + UBSan`, C++20 `TSan` (multi-threaded sync + render + replay + gateway), macOS `leaks --atExit` (`0` leaked bytes), Clang Static Analyzer (`0` issues), `./tools/verify-phase0.sh`, `./qnx/momentics/verify-fresh-clone.sh`, and QNX SDP 8.0 preset compatibility.

---

## 17. Subphase Implementation Plan (`4.1` – `4.10`)

| Subphase | Builds | Primary Inputs | Primary Outputs | Depends On | Completion Criteria |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **4.1 Building Renderer** | `shared/digital_twin` core, `SceneGraph`, `MeshBuilder`, `LayerManager`, `CameraController`, `BuildingRenderer`, `RenderSnapshot`, `"FVDT"` codec, `BsmDigitalTwinBridge` | `StaticBuildingDigitalModel`, `WorldStateSnapshot`, camera commands | Indexed 3D/2D building meshes, 8 camera modes, ray picking, `RenderSnapshot` | Phase 2, Phase 3 (`shared/spatial`, `geometry`) | All 6+ views, picking, and BSM sync verified; zero leaks/races |
| **4.2 Floor Renderer** | `FloorRenderer`, nav-graph/stair/door/window layers, floor grid, transparency & epistemic styling | `FloorModel`, `BuildingGraph`, dynamic door/exit/hazard states | Synchronized 2D/3D per-floor draw batches | 4.1 | Floor isolation, dynamic door/damage coloring, epistemic labels pass |
| **4.3 Live Sensor Visualization** | `SensorVisualizer` (`25` modalities, health/battery/RSSI/alarms/offline) | `UniversalSensorRegistry`, `SensorEvent` | Animated alarm glyphs & live sensor readouts | 4.1, 4.2, Phase 3.1–3.2 | All 25 sensor types & alarm/offline transitions tested |
| **4.4 Fire & Smoke Rendering** | `FireRenderer` (heatmaps, smoke plumes, airflow, flashover/backdraft, `10s/30s/1m/5m` scrub) | `FirePredictionResult`, `BuildingHazardSnapshot` | Translucent thermal/smoke overlay fields & horizon selectors | 4.2, Phase 3.4, 3.6 | Geometry legibility under overlays & 4-horizon switching pass |
| **4.5 Occupancy Visualization** | `OccupancyRenderer` (8 roles, trails, `10s/30s/60s` paths, crowd density, trapped alerts) | `OccupancyIntelligenceSnapshot` | Role glyphs, trajectory lines, congestion heat & trapped rings | 4.2, Phase 3.5 | All 8 roles, group density, and trapped halos pass |
| **4.6 Firefighter Tracking** | `FirefighterRenderer` (SCBA, HR/temp, PASS/Mayday, thermal, equipment, mission, ETA) | `SquadDigitalTwinSnapshot` | Dynamic color-coded responder markers & vitals/ETA overlays | 4.2, Phase 3.8 | SCBA warnings, PASS/Mayday alerts & exit ETA visual parity pass |
| **4.7 AI Decision Visualization** | `DecisionRenderer` (Best/Safe/Blocked routes, isolation actuators, commands, replan diffs) | `BuildingDecisionPlan`, `BuildingRiskAssessment` | Route ribbons, blocked markers, isolation glyphs & diff badges | 4.2, Phase 3.7, 3.9 | Route differentiation, isolation icons & replan highlights pass |
| **4.8 Mission Command Dashboard** | `DashboardModel` (3 pages, all 17 panels, docking, filters, search, bookmarks, Dark/Light, SVG/JSON export) + `qnx/gateway` read-model projection | `RenderSnapshot`, Phase 3 snapshots, `BsmDigitalTwinBridge` | `DashboardSnapshot`, layout actions, SVG/JSON/IPC exports | 4.1–4.7, `qnx/gateway` | All 17 panels, theme tokens, search/filter & read-only guard pass |
| **4.9 Time Replay & Blackbox** | `BlackboxRecorder`, `ReplayPlayer`, `ReplayController`, `"FVBB"` codec & journal verify/export | Live frames, BSM deltas, Phase 3 & system events | Append-only journal, keyframe seek, rate control, bookmarks | 4.1–4.8, `time::ReplayClock` | Bit-exact deterministic seek/reverse/export & zero live mutation pass |
| **4.10 Complete Verification** | Full scale (`1000+` sensors, `500` occupants, `100` FF, 60 FPS), ASan/TSan/leaks/SA, QNX readiness | Entire Phase 1–4 stack | Master Phase 4 Quality Gate Report & Signoff | 4.1–4.9 | All benchmarks, stress tests, sanitizers & repo gates 100% pass |

---

## 18. Risk Analysis & Mitigations

| Risk | Severity | Engineering Mitigation |
| :--- | :--- | :--- |
| **Frame budget > 16.67 ms at 100 floors / 5,000 rooms** | High | Cache static floor geometry per `map_revision`; floor-filter and spatial frustum/AABB cull inactive floors; batch triangles into contiguous arrays per material/layer. |
| **Lock contention between BSM sync and 60 FPS render** | High | Never render under `WorldStateManager::mutex_`. Copy compact snapshots once per sync and swap immutable `std::shared_ptr<const RenderSnapshot>` atomically. |
| **Opaque overlays hiding escape routes or exits** | Critical (Safety) | Enforce compile-time/runtime alpha ceiling (`<= 0.45`) on heat/smoke fills and strict back-to-front draw ordering placing routes, exits, and labels above overlays. |
| **Stale/Unknown data rendered as green/safe** | Critical (Safety) | Mandatory epistemic style mapper overrides fill/badge color whenever `EpistemicLabel` is `Unknown`, `Stale`, `Conflicting`, or `Invalid`. |
| **Unbounded memory growth in Blackbox or trails** | High | Fixed-capacity breadcrumb rings (`<= 128` pts) and bounded in-memory Blackbox window with chunked `"FVBB"` file rollover. |
| **Replay inadvertently triggering live commands** | Critical (Safety) | Separate `ReplayController` state channel with `is_read_only() == true`; `DashboardModel` blocks command submission hooks whenever active page is `BlackBox` or replay is active. |
| **QNX C++17 / GCC 12 `-Werror=alloc-size-larger-than`** | Medium | Out-of-line copy constructors and bounded copy helpers in `.cpp` for every snapshot struct holding `std::vector` fields. |
| **Replay non-determinism across platforms** | Medium | Use integer nanosecond timestamps, deterministic `std::map`/sorted entity ordering prior to mesh/journal emission, and FNV-1a checksum verification. |

---

## 19. Phase 4 Completion Definition ("Phase 4 Complete")

Phase 4 is complete **only when all of the following measurable acceptance criteria hold:**

1. All 10 subphases (`4.1`–`4.10`) compile cleanly under strict `-std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror` with zero warnings and zero TODO/placeholder/stub implementations.
2. All existing Phase 0–3 tests (`39/39`) plus all new Phase 4 unit, integration, rendering, replay, performance, stress, and concurrency tests pass `100%`.
3. End-to-end stress benchmark sustains `>= 1,000` sensors, `>= 500` occupants, and `>= 100` firefighters within `<= 16.67 ms` (`60 FPS`) frame generation budget, `< 50 ms` BSM-to-Twin sync latency, and `< 500 MB` RAM.
4. Zero memory leaks (`leaks --atExit` & `ASan+UBSan`), zero data races (`TSan`), zero Clang Static Analyzer issues, and deterministic bit-exact `"FVBB"` Blackbox replay verification.
5. `./tools/verify-phase0.sh` (including strict unidirectional dependency isolation) and `./qnx/momentics/verify-fresh-clone.sh` pass cleanly, with QNX SDP 8.0 native presets (`qnx-sdp8-x86_64`, `qnx-sdp8-aarch64`) preserved and verified (or transparently reported where host toolchain is absent).

---

## 20. Final Architecture Self-Review Checklist

| Audit Check | Status | Verification Basis |
| :--- | :--- | :--- |
| **Circular Dependencies** | **PASS (Zero Cycles)** | `shared/digital_twin` depends only downward (`sensors -> shared -> domain -> geometry -> units`); `qnx/building-state` bridges down into `digital_twin` |
| **Layer Violations** | **PASS** | Core C++17 `shared/digital_twin` contains zero references to `qnx/`, `gateway/`, `frontend/`, `simulation/`, or platform GUI SDKs |
| **Thread & Lock Ordering** | **PASS** | Single-owner non-copyable managers; sequential BSM-read -> Twin-write handoff; zero callbacks inside mutexes |
| **Memory Ownership** | **PASS** | Immutable `RenderSnapshot` value copies, bounded caches/ring buffers, RAII scoped sinks, zero raw `new`/`delete` |
| **QNX & C++17 Compliance** | **PASS** | Standard C++17 + POSIX/QNX-portable `<mutex>`, `<atomic>`, `<thread>`, `<filesystem>`; GCC 12 out-of-line vector copy discipline |
| **Safety Invariants Preserved** | **PASS** | BSM single truth, MOC dispatch authority preserved, read-only Blackbox replay, epistemic non-clear unknown/stale rendering, translucent overlays |
| **Documentation Completeness** | **PASS** | Covers all 20 required architectural deliverables cleanly in one canonical blueprint |
