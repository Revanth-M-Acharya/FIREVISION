# Phase 2.1.6 — Building Graph Completion Report

## Objective
Express static navigable/topological connectivity using the existing `shared/graph/` framework.

## Scope
`BuildingGraph`, `BuildingGraphNode`, `BuildingGraphEdge`, `StaticEdgeKind`, `BuildingGraphBuilder`, and `BuildingGraphSerializer` under `qnx/building-state/`.

## Out of scope
Pathfinding algorithms, route optimization, hazard-aware costs, mission planning, live availability, and a replacement graph framework.

## Implementation tasks
- Implemented `BuildingGraph` wrapping `graph::DirectedGraph<BuildingGraphNode, BuildingGraphEdge>` in `qnx/building-state/include/firevision/building_state/building_graph.hpp`.
- Implemented deterministic sorted construction (`BuildingGraphBuilder::build`) and `BuildingGraphSerializer` (`graph::GraphSerializer`) in `qnx/building-state/src/building_graph.cpp`.

## Expected deliverables
- Building-to-graph adapter, deterministic builder, serializer, tests, and documentation.

## Development checklist
- Preserved `shared/graph/` as the single graph implementation; no search or routing policy added.
- Documented disconnected components and one-way `Exit -> Exterior` directionality.

## Testing checklist
- Connected and disconnected structures (`IsolatedVault` has 0 edges).
- Doors, corridors, exits, and vertical connectors (`Staircase`, `Elevator`) across multiple floors.
- Directionality (`Exterior` sink has 0 outgoing edges).
- Dangling reference rejection (`ErrorCode::NotFound`).
- Deterministic construction across reversed input vectors and `BuildingGraphSerializer` check.

## Verification checklist
- `./tools/verify-phase0.sh`: Passed on macOS host (`AppleClang 21.0.0`, `cmake`), including `12/12` CTest suites and dependency isolation.
- QNX SDP 8.0 target build (`qnx-sdp8-aarch64`): **OPEN GATE (NOT RUN)** — QNX SDP 8.0 toolchain unavailable on this macOS host.

## Documentation updates required
- Added `DOCS/architecture/phase-2.1.6-building-graph.md` and `DOCS/verification/phase-2.1.6-completion.md`.

## Success criteria
Static building topology is faithfully and deterministically represented using `shared/graph/` and passes all host-side gates.

## Git commit policy
Committed on `phase-2.1.6/building-graph` only after all local build, test, dependency, link, and hygiene gates passed. Not pushed to remote.
