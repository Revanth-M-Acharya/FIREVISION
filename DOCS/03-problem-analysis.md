# 03 — Problem Analysis

## Problem statement

During a complex building emergency, observations arrive from different systems and people with different timing, quality, naming, and access paths. Command teams must reconcile these observations, understand how conditions affect floors and routes, coordinate dependent tasks, and preserve the rationale for decisions while conditions change. Fragmented views and manual handoffs can obscure uncertainty, dependencies, and the history of changed decisions.

## Current operational challenges

- **Fragmented evidence:** Sensor, building, team, and manual reports use separate interfaces and identifiers.
- **Time mismatch:** Event time and receipt time differ; delayed or duplicated observations can mislead unless shown explicitly.
- **Spatial ambiguity:** A sensor or team report may not map cleanly to a floor, zone, doorway, or route segment.
- **Dynamic risk:** A route considered viable earlier may become unsafe after new evidence.
- **Coordination dependencies:** Search, access, evacuation, staging, and verification tasks have prerequisites and resource conflicts.
- **Decision reconstruction:** A final status alone does not explain what was known when an action was approved.
- **Connectivity loss:** Field networks can partition or recover with buffered and out-of-order events.

## Root causes addressed

The core design issues are inconsistent event contracts, lack of a shared time-aware building state, weak linkage between evidence and decisions, and mission plans represented as static lists rather than dependency-aware graphs. FireVision addresses these by normalizing events, retaining provenance, materializing a versioned BSM, recomputing affected graph regions, and recording operator decisions as immutable events.

## Stakeholders and risks

Responders need concise, trusted information; command staff need authority and explainability; integrators need stable schemas; security and privacy owners need controlled access; facility owners need accurate maps and system boundaries. Primary risks include false-safe interpretation, stale data, incorrect building topology, unsafe route recommendations, alert overload, unauthorized actions, data exposure, and overconfidence in simulated evidence.

## Assumptions and limitations

Data quality and building maps are supplied by authorized owners and may be incomplete. FireVision cannot guarantee sensor correctness, radio availability, responder compliance, or incident outcomes. Risk scores are decision support and must not be presented as certainty. The simulator proves software behavior against defined scenarios; it cannot establish field safety or sensor validity.

## Alternatives considered

- **Manual-only coordination:** Preserves existing authority but leaves evidence reconciliation and audit fragmented.
- **Static dashboard:** Improves visibility but does not model dependencies or recompute impacted missions.
- **Fully autonomous dispatch:** Exceeds the approved authority boundary and adds unacceptable assurance burden for this baseline.
- **Simulator as product:** Misstates the product purpose and couples operational logic to synthetic inputs.

## Problem-to-capability trace

| Problem | Capability | Verification |
|---|---|---|
| Conflicting observations | Provenance-aware fusion and conflict state | Inject conflicting evidence; confirm no silent overwrite |
| Stale feeds | Freshness policy and degraded status | Stop feed; verify visible stale markers and held actions |
| Risk changes | BSM versioning and targeted graph recomputation | Replay hazard change; inspect affected dependencies |
| Unclear authority | Role-bound approval state machine | Attempt unauthorized approve/override |
| Poor reconstruction | Append-only Black Box and deterministic replay | Rebuild incident view from event sequence |
