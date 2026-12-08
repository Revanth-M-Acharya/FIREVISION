# 09 — Building State Model

## Purpose

The BSM is FireVision's versioned, time-aware model of building geometry, connectivity, hazards, access, occupants where authorized, sensors, and response resources. It represents what the system knows and how it knows it; it is not a claim that the model is complete or ground truth.

## Spatial hierarchy

`Site → Building → Floor → Zone → Location/Asset`. Traversable geometry is a directed graph of nodes and edges. Floors, zones, doors, stairs, elevators, exits, refuge areas, sensors, and staging locations have stable site-scoped IDs. Map revisions are immutable and effective-dated; active incidents pin the map revision used for each decision.

## Entity state

Each dynamic entity has: stable ID; entity type; state/value; unit; confidence; quality; freshness; event time; receive time; contributing evidence IDs; conflict/unknown flags; map/config version; and BSM version. Sensor state does not overwrite derived zone state without an explicit fusion result. Manual observations are attributed to an authenticated user and remain distinct from sensor observations.

## State vocabulary

- **Known:** Supported by acceptable current evidence under policy.
- **Inferred:** Derived from evidence or a model, with method and confidence recorded.
- **Conflicting:** Relevant evidence disagrees beyond policy tolerance.
- **Stale:** Last accepted observation exceeds configured freshness limit.
- **Unknown:** No acceptable evidence or computation is available.
- **Invalid:** Input failed validation or references an invalid map/configuration.
- **Simulated:** Evidence originates in the validation/demo environment.

These labels can coexist with hazard values. Unknown or stale critical state cannot be rendered as clear.

## Updates and consistency

The BSM service applies validated events in deterministic sequence. Event time orders domain interpretation; receive time supports latency and audit. Deduplication uses source and event id. Late events are retained and may trigger bounded recomputation; published state versions are monotonic. Consumers use version references and detect gaps. A snapshot includes map revision, configuration version, event sequence, generated time, and integrity hash.

## Spatial semantics

Zones define operational areas; edges define traversability and directional constraints. A route is valid only against a specific BSM and map version. Heat overlays are rendered as translucent estimates with legend and confidence; they do not obscure geometry, labels, exits, or route boundaries. Zone boundaries and hazard extents carry source and uncertainty metadata.

## Map quality and governance

Authorized facility personnel approve map import, coordinate system, units, floor elevations, connectivity, and emergency egress annotations. Changes are versioned, reviewed, and tested against known routes. Map errors are reportable incidents; an unverified map is marked as such and cannot support unrestricted route recommendations.

## Interface contract

Consumers read immutable snapshots and ordered deltas. A delta specifies prior and new version, changed entity IDs, event references, and whether recomputation is complete. If a version gap or incomplete computation is detected, consumer requests a snapshot and displays state as updating/degraded until reconciled.
