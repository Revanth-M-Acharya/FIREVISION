# Phase 4.1 — Building Renderer Architecture

Status: **Implemented and Locally Verified (Host C++17 & C++20 ASan+UBSan+TSan)**
Architecture Blueprint: [phase-4-architecture-freeze.md](../development/phase-4-architecture-freeze.md)
Verification Summary: See [phase-4.1-completion.md](../verification/phase-4.1-completion.md)

---

## 1. Scope & Responsibilities

Phase 4.1 implements the foundational **QNX-native C++17 Digital Twin Building Renderer** (`shared/digital_twin`) synchronized with `WorldStateManager` via `BsmDigitalTwinBridge` (`qnx/building-state`):

- **Scene Graph & Layers (`SceneGraph`, `LayerManager`):** Hierarchical `Root -> Building -> Floor -> Room/Wall/Door/Window/Staircase/Elevator/EscapeRoute` scene tree with dirty-flag world transform/AABB propagation, per-layer visibility & alpha controls, floor filtering, node selection, and epistemic visual safety rules (unknown/stale/conflicting entities never render green/clear).
- **Deterministic Parametric Meshes (`MeshBuilder`):** Indexed triangle meshes and wireframe lines for floor slabs, extruded room plates, perimeter walls, door portals, window openings, staircases, elevator shafts, and escape route ribbons.
- **8-Mode Camera & Ray Picking (`CameraController`, `BuildingRenderer::pick_ray`):** `TopView`, `Isometric3D`, `Perspective`, `Orthographic`, `SectionView` (live Z-clipping), `ExplosionView` (vertical floor separation), `FreeCamera`, and `TrackingCamera` with smooth interpolation (`reduced_motion` support) and two-phase ray-AABB + ray-triangle picking.
- **Immutable Frame Output & Wire Codec (`RenderSnapshot`, `DigitalTwinBinaryCodec`):** Publishes `std::shared_ptr<const RenderSnapshot>` frames and provides `"FVDT"` (`0x46564454U`) FNV-1a checksummed binary serialization + JSON summary export.

```mermaid
flowchart LR
    W[WorldStateManager] --> B[BsmDigitalTwinBridge]
    B -->|load_building / incremental door+epistemic sync| R[BuildingRenderer]
    R --> SG[SceneGraph]
    R --> LM[LayerManager]
    R --> CC[CameraController]
    R -->|render_frame| RS[Immutable RenderSnapshot]
    RS --> C[DigitalTwinBinaryCodec FVDT + JSON]
```

---

## 2. File Manifest

| Layer | File | Role |
| :--- | :--- | :--- |
| Digital Twin (`shared/digital_twin`) | [CMakeLists.txt](../../shared/digital_twin/CMakeLists.txt) | Defines `firevision_digital_twin` C++17 static library |
| Digital Twin | [digital_twin.hpp](../../shared/digital_twin/include/firevision/digital_twin/digital_twin.hpp) | Umbrella header |
| Digital Twin | [digital_twin_types.hpp](../../shared/digital_twin/include/firevision/digital_twin/digital_twin_types.hpp) / [.cpp](../../shared/digital_twin/src/digital_twin_types.cpp) | Matte command palette, `Mat4x4`, `Ray3D`, `TwinMeshData`, `EntityRef`, `TwinLayer`, `TwinViewMode`, `EpistemicVisualStatus` |
| Digital Twin (`scene`) | [layer_manager.hpp](../../shared/digital_twin/include/firevision/digital_twin/scene/layer_manager.hpp) / [.cpp](../../shared/digital_twin/src/scene/layer_manager.cpp) | Layer visibility, opacity caps, floor filtering, epistemic safety color overrides |
| Digital Twin (`scene`) | [scene_graph.hpp](../../shared/digital_twin/include/firevision/digital_twin/scene/scene_graph.hpp) / [.cpp](../../shared/digital_twin/src/scene/scene_graph.cpp) | Single-owner hierarchical scene tree, dirty transforms, explosion offsets, selection |
| Digital Twin (`rendering`) | [mesh_builder.hpp](../../shared/digital_twin/include/firevision/digital_twin/rendering/mesh_builder.hpp) / [.cpp](../../shared/digital_twin/src/rendering/mesh_builder.cpp) | Deterministic indexed triangle & escape-route line generators |
| Digital Twin (`camera`) | [camera_controller.hpp](../../shared/digital_twin/include/firevision/digital_twin/camera/camera_controller.hpp) / [.cpp](../../shared/digital_twin/src/camera/camera_controller.cpp) | 8 view modes, zoom/pan/orbit, interpolation, section/explosion params, screen ray cast |
| Digital Twin (`rendering`) | [render_snapshot.hpp](../../shared/digital_twin/include/firevision/digital_twin/rendering/render_snapshot.hpp) / [.cpp](../../shared/digital_twin/src/rendering/render_snapshot.cpp) | Immutable `RenderSnapshot`, `RenderMeshBatch`, `RenderFrameStats` |
| Digital Twin (`rendering`) | [building_renderer.hpp](../../shared/digital_twin/include/firevision/digital_twin/rendering/building_renderer.hpp) / [.cpp](../../shared/digital_twin/src/rendering/building_renderer.cpp) | Full building loading, frame assembly, Z-clipping, ray picking, atomic snapshot swap |
| Digital Twin (`serialization`) | [digital_twin_codec.hpp](../../shared/digital_twin/include/firevision/digital_twin/serialization/digital_twin_codec.hpp) / [.cpp](../../shared/digital_twin/src/serialization/digital_twin_codec.cpp) | `"FVDT"` (`0x46564454U`) FNV-1a checksummed binary codec + JSON summary |
| QNX Service (`qnx/building-state`) | [bsm_digital_twin_bridge.hpp](../../qnx/building-state/include/firevision/building_state/bsm_digital_twin_bridge.hpp) / [.cpp](../../qnx/building-state/src/bsm_digital_twin_bridge.cpp) | Monotonic `WorldStateManager` -> `BuildingRenderer` synchronization bridge |
| Tests (`tests/unit`) | [phase4_1_building_renderer_test.cpp](../../tests/unit/phase4_1_building_renderer_test.cpp) | Unit, 6-view, picking, layer culling, BSM sync, `"FVDT"` codec, and 4-thread concurrency verification |
