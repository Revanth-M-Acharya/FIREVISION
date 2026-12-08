# 01 — Project Constitution

**Purpose.** Establish the principles, authority boundaries, and decision rules governing FireVision.

## Mission

FireVision helps authorized emergency command teams maintain a timely, shared understanding of an incident and coordinate safer, explainable response missions across a building.

## Product identity

- **Product:** FireVision.
- **Product category:** Real-time Emergency Mission Orchestration Platform (EMOP).
- **Core:** Mission Orchestration Core (MOC), hosted on QNX.
- **Validation tool:** Digital Incident Simulator (DIS), isolated to development, validation, and demonstration.

## Constitutional principles

1. **Human command authority:** FireVision recommends and records. A designated commander authorizes operational dispatch and retains override authority.
2. **Safety before completion:** A mission may be held or rejected when prerequisites, data freshness, route safety, or resource readiness cannot be established.
3. **Evidence and provenance:** Every consequential state transition records source, event time, receive time, confidence, rule/model version, and actor.
4. **Graceful degradation:** Missing or conflicting inputs are visible as uncertainty; the platform does not silently convert unknown to safe.
5. **Bounded deterministic core:** Time-critical orchestration behavior is explicit, testable, bounded, and isolated from non-critical presentation workloads.
6. **Interoperability:** Sources are replaceable adapters behind versioned contracts. The core does not depend on the simulator.
7. **Least privilege:** Identity, role, site, and action scope are enforced at service boundaries.
8. **Explainable recommendations:** Operators can inspect the evidence, constraints, and changes that produced a recommendation.
9. **Operational clarity:** The interface prioritizes incident status, floor visibility, mission decisions, and alarms over decorative content.
10. **Verified claims:** Demonstration behavior is labeled as simulated; no prototype result is represented as certified operational capability.

## Decision rights

The incident commander controls operational mission approval, modification, hold, cancellation, and escalation. The MOC owns state consistency, feasibility checks, graph updates, conflict detection, and recommendation provenance. Integrating systems own their source observations and timestamps. Administrators manage configuration and access but cannot rewrite historical audit events.

## Release gates

No release progresses to operational use without: threat and hazard analysis; requirements-to-test traceability; deterministic replay evidence; failure and recovery tests; security review; target QNX timing and resource measurements; human-factors evaluation; data-retention and privacy approval; and site/jurisdiction authorization. A hackathon demonstration is explicitly non-operational.

## Definition of done

A feature is complete when its requirement is implemented, observable, access-controlled, failure behavior is documented, audit behavior is verified, and acceptance evidence is linked in the verification record. Safety-relevant features also require independent review and scenario-based testing.
