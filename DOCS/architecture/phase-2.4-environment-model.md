# Phase 2.4 — Environment Model Specification

**Module:** `qnx/building-state/` (`firevision::building_state::EnvironmentModelTracker`, `EnvironmentSnapshot`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (Hazard extents, source/uncertainty metadata, stale/conflicting states)

## 1. Environmental & Hazard Data Separation

- `EnvironmentSourceKind` explicitly separates `Measured`, `Modeled`, `Simulated`, and `ManualReport` observations.
- `EnvironmentalZoneCondition` captures typed physical quantities (`units::Temperature`, `units::SmokeDensity`, `units::GasConcentration`, `units::Visibility`, `units::Humidity`, `units::Pressure`) and `DynamicObservationMeta`.
- `HazardRegion` captures `HazardId`, `FloorId`, optional `ZoneId`, `HazardCategory`, floor-contained `geometry::Polygon`, normalized `intensity` `[0.0, 1.0]`, and `DynamicObservationMeta`.
- **No safety thresholds or simulation:** This layer establishes no risk scoring, evacuation advice, or fire/smoke propagation simulation.

## 2. Uncertainty, Conflicts, and Staleness

- Static zones initialize as `EpistemicLabel::Unknown`.
- Disagreeing fresh sources trigger `EpistemicLabel::Conflicting`; expired `receive_time` transitions to `EpistemicLabel::Stale`; synthetic sources retain `Simulated`.
- Out-of-order older `event_time` updates are rejected.
