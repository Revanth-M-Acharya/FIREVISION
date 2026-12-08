# 06 — Overall System Architecture

## System context

FireVision receives real authorized observations through source adapters. The Digital Incident Simulator is an external synthetic source for validation and demonstration only. Both paths use the same versioned ingress contract; simulator identity and environment are visibly tagged and isolated. The platform validates, fuses, models, assesses, orchestrates, dispatches only after human approval, and records every consequential transition.

## Components and ownership

| Component | Responsibility | Execution boundary |
|---|---|---|
| Source adapters | Protocol termination, identity, normalization, buffering | Gateway/edge environment |
| Event validation | Schema, freshness, units, range, replay protection | Isolated ingress service |
| Sensor fusion | Correlation, confidence, conflict and provenance | Compute service |
| BSM service | Versioned building/floor/zone/edge/team state | QNX-targeted core service |
| Assessment service | Hazard, exposure, route constraints and rationale | QNX-targeted core service |
| MOC | Mission graph updates, feasibility, assignment and lifecycle policy | QNX |
| Dispatch adapter | Approved command delivery, ack, retry and failure reporting | Integration boundary |
| Black Box | Durable append-only event journal and replay index | Durable storage service |
| API/presentation gateway | Read models, subscriptions, identity propagation | Non-safety-critical service |
| Operator UI | Command Center, Black Box, Guide | Web client |
| DIS | Scenario clock and synthetic event production | Validation/demo environment only |

## Runtime flow

```mermaid
sequenceDiagram
  participant S as Source adapter
  participant V as Validation/fusion
  participant B as BSM
  participant A as Assessment
  participant M as QNX MOC
  participant O as Operator
  participant D as Dispatch adapter
  participant L as Black Box
  S->>V: Versioned observation
  V->>L: Accepted/rejected event with provenance
  V->>B: Normalized observation
  B->>A: New BSM version
  A->>M: Risk and constraints
  M->>L: Recommendation and graph delta
  M->>O: Approval-required mission
  O->>M: Authorized decision
  M->>L: Decision and state transition
  M->>D: Approved idempotent dispatch
  D->>M: Delivery/ack status
  D->>L: Dispatch outcome
```

## Deployment and trust zones

Separate source networks, ingress, core QNX execution, durable record, presentation access, and validation/demo networks. Enforce authenticated, allow-listed, encrypted service links and site-specific firewall policy. The simulator must not share production signing keys, dispatch routes, or persistent operational data. The QNX MOC receives bounded messages and has no direct browser-facing endpoint.

## Failure containment

Adapters isolate protocol faults. Validation rejects malformed or replayed input without corrupting state. Core service supervision restarts failed processes under declared limits and publishes degraded status. Durable journal failure prevents claiming successful audit persistence and may place operational actions on hold. UI/API loss does not alter core state. Dispatch delivery is at-least-once with idempotency at the receiving boundary; the UI reports acknowledgement separately from send completion.

## Architectural decisions

- The MOC is the authoritative owner of mission lifecycle state.
- The BSM is a materialized current view; the event journal is the audit/replay source.
- Simulator and real sources differ by provenance and trust configuration, not by downstream core logic.
- Human approval is required before operational dispatch.
- No architecture component may infer safe state from absence of events.
