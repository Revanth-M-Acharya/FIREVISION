# Phase 2.1.7 — Static Building Validation Specification

**Module:** `qnx/building-state/` (`firevision::building_state::StaticBuildingValidator`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (Map quality and governance), [shared/validation](../../shared/validation/include/firevision/validation/validation.hpp)

## 1. Whole-Building Validation Architecture

`StaticBuildingValidator::validate()` evaluates the complete `StaticBuildingModel` in one deterministic, non-mutating pass without short-circuiting:

1. **Per-module validators:** Composes `BuildingIdentityValidator`, `FloorCollectionValidator`, `RoomCollectionValidator`, `InfrastructureValidator`, and `ZoneCollectionValidator`.
2. **Cross-entity invariants:**
   - `BSM-X-001`: All collections share the same `BuildingId` as `BuildingIdentity`.
   - `BSM-X-002`: `BuildingIdentity.declared_floor_count == floors.floors.size()`.
   - `BSM-X-003-*`: Ordered floors have strictly increasing `elevation`.
   - `BSM-X-004-*`: Non-zero `RoomModel::zone_id` resolves to a `ZoneModel` on the same `floor_id`.
   - `BSM-X-005`: `BuildingGraphBuilder::build()` succeeds consistently.
   - `BSM-W-001` (Warning): Advises if no static `ExitModel` is defined.

## 2. Diagnostic Ordering & Non-Repair Guarantee

- Input `StaticBuildingModel` is strictly `const` — invalid data is never silently coerced, repaired, or dropped.
- Issues are sorted deterministically by `(severity desc, code, rule)`.
- `StaticValidationReport::throw_if_invalid()` raises `validation::ValidationException` containing the full `validation::ValidationReport`.
