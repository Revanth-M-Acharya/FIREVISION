# Phase 2.2 — Dynamic Building State Specification

**Module:** `qnx/building-state/` (`firevision::building_state::DynamicBuildingStateTracker`, `DynamicBuildingStateSnapshot`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (Entity state vocabulary, freshness, provenance, immutable snapshots), [12-data-models.md](../12-data-models.md) (`BSMEntityState`)

## 1. Epistemic Vocabulary & Uncertainty Rules

- Every dynamic entity state carries `DynamicObservationMeta` (`source_id`, `provenance`, `epistemic`, `confidence`, `event_time`, `receive_time`, `evidence_id`).
- Static infrastructure (`doors`, `elevators`, `stairs`, `exits`) initializes explicitly as `EpistemicLabel::Unknown` — unknown state is never silently treated as passable/safe.
- **Conflict detection:** When two distinct fresh sources disagree on state, the resulting state is marked `EpistemicLabel::Conflicting`.
- **Staleness:** When `now - receive_time > freshness_limit`, entries transition to `EpistemicLabel::Stale`.
- **Timestamp ordering:** Out-of-order updates with `event_time < previous.event_time` are rejected without corrupting current state.

## 2. Concurrency, Bounds & Events

- `DynamicBuildingStateTracker` synchronizes updates with `std::mutex` and returns immutable value snapshots (`DynamicBuildingStateSnapshot`).
- Bounded limits: `kMaxDynamicEntities = 4096`, `kMaxDynamicHistoryEntries = 1024`.
- Updates optionally publish `events::Event` records through `events::EventDispatcher` without taking over MOC mission authority.
