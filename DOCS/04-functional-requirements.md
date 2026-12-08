# 04 — Functional Requirements

Requirements are normative. `Shall` is mandatory. Verification methods: **T** test, **I** inspection, **A** analysis, **D** demonstration.

| ID | Requirement | Verification |
|---|---|---|
| FR-001 | The platform shall accept versioned events from authenticated real-source adapters and the isolated validation simulator adapter. | T |
| FR-002 | Each event shall retain source identity, event time, receive time, sequence/idempotency key, schema version, quality, and provenance. | T/I |
| FR-003 | The ingress path shall validate schema, identity, units, ranges, and site/building references; rejected events shall be reason-coded and auditable. | T |
| FR-004 | The fusion service shall correlate observations by configured spatial and temporal rules and represent conflict and uncertainty explicitly. | T/A |
| FR-005 | The BSM shall expose current state, confidence, freshness, source evidence, and monotonically increasing version for floors, zones, edges, sensors, and teams. | T |
| FR-006 | The assessment service shall identify affected areas, candidate routes, constraints, and risk reasons using versioned policies. | T/A |
| FR-007 | The MOC shall create a DMG containing missions, prerequisites, resource requirements, hazards, status, and evidence links. | T |
| FR-008 | A material BSM or resource change shall invalidate and recompute only affected graph elements, preserving unaffected IDs and decision history. | T |
| FR-009 | The platform shall detect dependency cycles, incompatible assignments, unavailable resources, and route invalidation before presenting a mission for approval. | T |
| FR-010 | The platform shall present each recommendation with rationale, evidence references, uncertainty, constraints, and algorithm/policy version. | T/D |
| FR-011 | Operational missions shall require an authenticated, authorized human approval before dispatch; hold, modify, cancel, and override actions shall record actor and reason. | T |
| FR-012 | The dispatch adapter shall provide idempotent delivery, acknowledgement tracking, retry policy, and explicit delivery failure state. | T |
| FR-013 | The platform shall track mission lifecycle: proposed, awaiting approval, approved, dispatched, acknowledged, active, blocked, completed, cancelled, or failed. | T |
| FR-014 | The platform shall maintain an append-only event record of observations, state changes, recommendations, approvals, overrides, dispatches, and acknowledgements. | T/A |
| FR-015 | Authorized users shall search and filter the Black Box by incident, time, floor/zone, source, mission, event type, actor, and severity. | T/D |
| FR-016 | Replay shall reconstruct the operator-visible state at a selected event time without issuing operational commands. | T |
| FR-017 | The Command Center shall show a 3D exploded building and synchronized 2D tactical floor view; selecting a floor shall select its floor plan and linked overlays. | T/D |
| FR-018 | The UI shall distinguish confirmed, inferred, stale, conflicting, missing, and simulated information using text/shape as well as color. | T/D |
| FR-019 | The Guide shall explain product boundary, architecture, mission lifecycle, BSM, DMG, algorithms, and simulator role using the same terminology as this suite. | I/D |
| FR-020 | The platform shall expose health, feed freshness, clock status, queue lag, and service degradation to authorized operators. | T |
| FR-021 | Administrators shall configure site maps, source mappings, freshness thresholds, policies, roles, and retention through controlled, versioned changes. | T/I |
| FR-022 | The platform shall isolate demo data, credentials, and dispatch endpoints from operational environments. | T/A |
| FR-023 | The platform shall support export of authorized incident records with integrity metadata and access audit. | T |
| FR-024 | The platform shall preserve audit continuity across restart and reconcile buffered events with deduplication. | T |

## Acceptance rules

No requirement is accepted solely from a static mock. Safety-relevant requirements require scenario tests, fault injection, and review of recorded evidence. UI acceptance includes keyboard access, readable uncertainty, and operator comprehension testing.
