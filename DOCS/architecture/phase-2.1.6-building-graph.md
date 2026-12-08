# Phase 2.1.6 — Building Graph Specification

**Module:** `qnx/building-state/` (`firevision::building_state::BuildingGraph`, `BuildingGraphBuilder`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (Directed graph of nodes and edges for traversable geometry), [shared/graph](../../shared/graph/include/firevision/graph/graph.hpp)

## 1. Domain-to-Graph Mapping

- Uses `firevision::graph::DirectedGraph<BuildingGraphNode, BuildingGraphEdge>` directly without replacing or duplicating `shared/graph/`.
- **Nodes:**
  - `RoomModel` -> `(SpaceKind::Room, room.id, room.floor_id)`
  - `CorridorModel` -> `(SpaceKind::Corridor, corridor.id, corridor.floor_id)`
  - `StaircaseModel` / `ElevatorModel` -> one landing node per connected/served floor `(SpaceKind, infra_id, floor_id)`
  - `ExitModel` -> `(SpaceKind::Exit, exit.id, exit.floor_id)`
  - `Exterior` -> single boundary sink `(SpaceKind::Exterior, 0, 0)` when exterior exits exist
- **Edges (`StaticEdgeKind`):**
  - `CorridorLink` (bidirectional between corridor and `connected_rooms`)
  - `StairTransition` / `ElevatorTransition` (bidirectional between vertically adjacent sorted floors, length = `|Δelevation|`)
  - `DoorPortal` (bidirectional between `space_a` and `space_b` on `door.floor_id`)
  - `ExitPortal` (bidirectional `connected_space <-> Exit`; **one-way directed** `Exit -> Exterior` when `leads_exterior == true`)

## 2. Invariants & Limitations

- Input collections are sorted by ID prior to graph construction so node/edge IDs are deterministic regardless of input ordering.
- Disconnected components (isolated rooms) are preserved with zero outgoing edges.
- Contains **no** pathfinding, shortest-path, hazard cost, or mission planning logic.
