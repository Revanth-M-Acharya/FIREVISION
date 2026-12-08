# 14 — Scenario Design

## High-rise office fire with changing access

This synthetic scenario validates platform behavior and demonstrates the product. It is not operational evidence or a responder procedure. No real dispatch endpoint is connected.

An eight-floor office has mapped zones, stairs, lifts, exits, sensors, building-system status, and three synthetic teams. DIS sends timestamped events through the normal ingress contract. Roles include commander, operations officer, dispatcher, and read-only reviewer.

| Phase | Synthetic event | Expected behavior |
|---|---|---|
| Baseline | Map and sensor health load | Show map revision and feed state; do not imply clearance |
| Alert | Heat/smoke on floor 3 | Highlight floor 3 in 3D; synchronize 2D; label simulated data |
| Corroborate | Sources agree; one sensor is stale/conflicting | Show conflict, freshness, confidence, and evidence |
| Initial plan | Search, isolate, staging objectives | Build dependencies and candidates; require approval |
| Approval | Commander approves one, holds another | Record actor, reason, versions; stub acknowledgement only |
| Escalation | Smoke affects a stair edge | Update BSM; invalidate route; block dependent mission and show alternatives |
| Manual report | Corridor reported blocked | Attribute user observation and recompute affected graph |
| Recovery | Sensor returns; corridor is verified per scenario policy | Update evidence and require review if mission changed |
| Replay | Scenario closes | Read-only Black Box replay; verify no operational command |

## Pass criteria

Events are deduplicated and synthetic provenance remains visible. Stale/conflicting/unknown data stays explicit. Floor selection synchronizes. Hazard changes invalidate impacted dependencies and preserve history. Human approval gates stub dispatch. Replay reconstructs displayed states.

## Fault variants

Inject duplicate and out-of-order events, clock skew, ingress loss, core restart, audit storage failure, invalid floor reference, map revision change, no available team, and lost dispatch acknowledgement. Expected behavior: visible degradation, bounded recovery, no duplicate or unauthorized dispatch.

Fixtures are fictional and versioned outside production records. Demo reset clears scenario state without altering validation evidence.
