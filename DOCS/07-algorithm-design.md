# 07 — Algorithm Design

## Processing pipeline

1. **Authenticate and validate:** Verify source identity, schema version, signature/transport trust, time bounds, units, map references, and idempotency key. Reject or quarantine invalid events with reason.
2. **Normalize:** Convert units and source-specific identifiers to canonical site, building, floor, zone, sensor, team, and hazard identifiers. Preserve original payload hash and source reference.
3. **Correlate and fuse:** Apply configured spatial-temporal windows and source quality policy. Maintain observations separately; derive an estimate with confidence and conflict flags. A weak observation does not erase a strong contradictory observation.
4. **Materialize BSM:** Apply accepted event in deterministic order, update freshness and confidence, and increment state version. Out-of-order events are either recomputed within the allowed window or retained as late evidence without rewinding current state.
5. **Assess situation:** Identify affected zones and edges, evaluate hazard rules, calculate route feasibility and explainable risk factors, and mark unknown constraints.
6. **Update DMG:** Determine impacted nodes/edges; invalidate dependent recommendations; recalculate topological order and assignments; preserve stable IDs where the mission intent remains equivalent.
7. **Gate and recommend:** Reject impossible/unsafe candidates; mark conditional candidates with unmet prerequisites; present alternatives with factors and uncertainty. Critical unknowns force hold.
8. **Approve and dispatch:** Validate current graph and BSM versions at approval time, recheck authorization, then issue idempotent dispatch. If state changed, require review again.
9. **Record:** Append input, rule outcomes, state transitions, recommendation, decision, dispatch and acknowledgement references.

## Risk assessment

Risk is a structured assessment, not an unqualified scalar. For a candidate route or zone, compute configured factors for hazard severity, exposure, uncertainty, freshness, route capacity, access status, and responder/team capability. A policy maps factor values into `acceptable`, `conditional`, `prohibited`, or `unknown`. The result includes factor contributions, thresholds, evidence, and policy version. Risk bands are site-configured and reviewed by safety authority; no universal numeric cutoff is assumed here.

## Route computation

Represent the building as a directed graph. Nodes represent locations or safe areas; edges represent traversable segments with direction, access, capacity, and hazard state. Remove prohibited edges, assign non-negative costs to remaining edges, then find feasible routes using a deterministic shortest-path implementation. Cost is a configured combination of travel time, exposure, congestion, uncertainty, and operational constraints. Unknown critical edge state is blocked or conditional per policy, never silently free. Tie breaks use stable edge identifiers for replay determinism.

## Mission planning

Construct a directed acyclic dependency graph from objectives, prerequisites, resources, and hazards. Validate acyclicity; identify parallelizable nodes; allocate exclusive resources with deterministic policy and explicit conflict reporting. A changed input invalidates descendants of affected evidence/constraints and recomputes that subgraph. No mission is dispatched on a stale BSM or graph version.

## Confidence and freshness

Confidence represents evidence quality under configured source policy and is distinct from hazard severity. Freshness is derived from event time, receipt time, source clock quality, and configured threshold. Display confidence and age separately. Conflict is a first-class state. A stale critical observation transitions to unknown/degraded; it does not imply hazard clearance.

## Determinism and safeguards

Use fixed-point or explicitly bounded numeric representation where cross-platform reproducibility requires it. Version policy, map, algorithm, and source calibration. Record random seeds if any probabilistic component is introduced. Machine-learning perception may propose detections but cannot bypass validation, authority gates, or explainability requirements. Any such model requires a separate model card, validation set, drift monitoring, and safety review.

## Complexity bounds

Set configured limits for building nodes/edges, events per interval, graph nodes, and recomputation budget. On limit exhaustion, retain last valid state, mark computation degraded, and request operator review; never partially publish an unmarked graph.
