# Phase 4.2 — Floor Renderer Architecture

Status: **Implemented and Locally Verified (Host C++17 & C++20 ASan+UBSan+TSan)**
Architecture Blueprint: [phase-4-architecture-freeze.md](../development/phase-4-architecture-freeze.md)
Verification Summary: See [phase-4.2-completion.md](../verification/phase-4.2-completion.md)

---

## 1. Scope & Design

Phase 4.2 implements **per-floor tactical visualization (`FloorRenderer`)** synchronized directly with `WorldStateManager` via `BsmDigitalTwinBridge::sync_floor_renderer(...)`:

- **Floor Visibility, Filtering & Transparency:** `set_floor_visible`, `set_floor_filter`, and `set_floor_alpha` isolate individual plates or modulate transparency smoothly.
- **Metric Tactical Grid & Room Labels:** Configurable grid spacing (`set_grid_spacing`) aligned to floor footprint bounds plus room labels colored by epistemic safety rules (`Unknown`/`Stale`/`Conflicting` never render green/clear).
- **Navigation Graph & Stair Connectivity:** Renders passable/blocked floor circulation edges (`nav_graph_lines`) and vertical stair transition connectors (`stair_connector_lines`).
- **Translucent Hazard/Fire/Smoke/Safe Overlays & Structural Damage:** `FloorZoneOverlaySpec` enforces `alpha <= 0.45f` so geometry, exits, labels, and navigation paths stay visible underneath.
- **Dynamic Door & Window States:** `FloorPortalState` maps `DoorVisualState` (`Open`, `Closed`, `Locked`, `Blocked`, `Breached`) and `WindowVisualState` (`Intact`, `Open`, `BrokenVenting`, `Blocked`) to matte command colors.
- **2D Polygon Room Picking:** `pick_room_at(floor_id, x_m, y_m)` executes deterministic ray-casting point-in-polygon room lookup.

```mermaid
flowchart LR
    W[WorldStateManager] --> B[BsmDigitalTwinBridge::sync_floor_renderer]
    B --> FR[FloorRenderer]
    FR --> F[FloorTacticalFrame]
    F --> G[Grid & Nav/Stair Lines]
    F --> O[Translucent Zone/Damage Meshes]
    F --> P[Door & Window Portals + Labels]
```

---

## 2. File Manifest

| File | Role |
| :--- | :--- |
| [floor_renderer.hpp](../../shared/digital_twin/include/firevision/digital_twin/rendering/floor_renderer.hpp) / [.cpp](../../shared/digital_twin/src/rendering/floor_renderer.cpp) | `FloorRenderer`, `FloorTacticalFrame`, `FloorZoneOverlaySpec`, `FloorPortalState`, `FloorNavEdgeSpec` |
| [bsm_digital_twin_bridge.hpp](../../qnx/building-state/include/firevision/building_state/bsm_digital_twin_bridge.hpp) / [.cpp](../../qnx/building-state/src/bsm_digital_twin_bridge.cpp) | Added `sync_floor_renderer(...)` seeding floors, rooms, portals, nav edges, and stairs |
| [digital_twin.hpp](../../shared/digital_twin/include/firevision/digital_twin/digital_twin.hpp) & [CMakeLists.txt](../../shared/digital_twin/CMakeLists.txt) | Exposed and linked `floor_renderer` inside `firevision_digital_twin` |
| [phase4_2_floor_renderer_test.cpp](../../tests/unit/phase4_2_floor_renderer_test.cpp) & [CMakeLists.txt](../../tests/unit/CMakeLists.txt) | Functional, epistemic, translucent alpha, BSM sync, and 4-thread concurrency tests |
