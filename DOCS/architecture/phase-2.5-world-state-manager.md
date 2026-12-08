# Phase 2.5 — World State Manager Specification

**Module:** `qnx/building-state/` (`firevision::building_state::WorldStateManager`, `WorldStateSnapshot`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (Deterministic sequence, deduplication, monotonic BSM versions, immutable snapshots, integrity hash)

## 1. Ownership & Concurrency

- `WorldStateManager` is the single authoritative owner of mutable BSM state (static anchor, `DynamicBuildingStateTracker`, `SensorRegistry`, and `EnvironmentModelTracker`) protected by `std::mutex`.
- Readers obtain immutable value snapshots (`WorldStateSnapshot`) containing `bsm_version`, `map_revision`, `captured_at`, `dynamic_state`, `environment`, `sensors`, `degraded` status, and a deterministic 64-bit `integrity_hash`.
- Never owns MOC mission lifecycle, policy enforcement, or dispatch authority.

## 2. Deduplication, Versioning & Diagnostics

- Updates require an `UpdateEnvelope` `(source_id, event_sequence)`. Duplicate envelopes and invalid updates are rejected without mutating prior valid state or incrementing `bsm_version`.
- Bounded deduplication history (`kMaxWorldDedupEntries = 8192`).
- Implements `diagnostics::DiagnosticProvider` (`ServiceStatus::Healthy` / `Degraded`, `VersionInfo`, `HealthSnapshot`, `RuntimeMetrics`).
