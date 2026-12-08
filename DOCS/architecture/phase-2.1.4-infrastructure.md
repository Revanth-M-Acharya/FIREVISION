# Phase 2.1.4 — Infrastructure Specification

**Module:** `qnx/building-state/` (`firevision::building_state::InfrastructureCollection`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (Stable site-scoped IDs for doors, stairs, elevators, exits; static vs. dynamic separation)

## 1. Static Infrastructure Entities (No Dynamic Operational State)

| Entity | Identity | Key Static Attributes | Boundary with Dynamic State (Phase 2.2) |
|---|---|---|---|
| `CorridorModel` | `CorridorId` | `floor_id`, `centerline` (`LineSegment`), `width`, `connected_rooms` | No smoke/hazard or passability flags |
| `DoorModel` | `DoorId` | `floor_id`, `position`, `width`, `space_a`, `space_b`, `fire_rated` | No open/closed/locked dynamic state |
| `WindowModel` | `WindowId` | `floor_id`, `room_id`, `position`, `width`, `sill_height`, `egress_capable` | No broken/venting dynamic state |
| `StaircaseModel` | `domain::ids::StairId` | `building_id`, `position`, `width`, `connected_floors` (`>= 2`), `enclosed` | No blocked/passable dynamic state |
| `ElevatorModel` | `domain::ids::ElevatorId` | `building_id`, `position`, `cab_size`, `served_floors` (`>= 2`), `firefighter_service_capable` | No live car position or operational status |
| `ExitModel` | `domain::ids::ExitId` | `floor_id`, `position`, `width`, `connected_space`, `leads_exterior` | No exit availability dynamic state |

## 2. Connectivity & Validation Semantics

- `SpaceRef` (`SpaceKind` + `uint64_t id`) links doorways and exits to rooms, corridors, staircases, elevators, exits, or `Exterior`.
- `InfrastructureValidator` enforces unique IDs per family, finite geometry and positive widths, `>= 2` distinct valid floors on staircases/elevators, `space_a != space_b` on doors, and valid references against `FloorCollection` and `RoomCollection`.

## 3. Serialization Contract (`InfrastructureSerializer`)

- Wire header: magic `0x4656494E` (`"FVIN"`) + `ContractVersion{1, 0, 0}`.
- Bounded collection limits (`kMaxInfraItemsPerFamily = 4096`, `kMaxConnectedRefs = 256`).
