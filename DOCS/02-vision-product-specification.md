# 02 — Vision & Product Specification

## Vision

Give emergency commanders a current, traceable operational picture and a disciplined way to turn incident evidence into coordinated, reviewable missions.

## Users and jobs

| User | Primary job | FireVision support |
|---|---|---|
| Incident commander | Set priorities and authorize response | Situation summary, mission approval, override and escalation |
| Operations officer | Coordinate teams and tasks | Mission graph, dependencies, assignments, progress |
| Safety officer | Identify hazards and exposure | Building state, uncertainty, route and zone risk |
| Dispatcher | Maintain communications and acknowledgements | Assignment delivery, status tracking, event timeline |
| Analyst/reviewer | Reconstruct decisions | Search, provenance, replay, exportable audit |
| System administrator | Configure integrations and roles | Health, connector status, policy and access controls |

## Product scope

FireVision ingests authorized observations, validates and fuses them, maintains a versioned Building State Model (BSM), assesses situation and route risk, creates and updates a Dynamic Mission Graph (DMG), presents recommendations, records approvals and execution events, and exposes an auditable incident timeline.

The baseline includes three operator-facing pages: Command Center, Black Box, and Guide. It does not include autonomous dispatch, autonomous building control, fire suppression control, a replacement for radio/command protocols, or a production simulation engine.

## Operating modes

- **Operational:** Connected to authorized production sources; actions follow configured role and approval policy.
- **Degraded:** One or more feeds or services are unavailable/stale; affected values are marked and unsafe recommendations are held.
- **Validation/demo:** DIS emits synthetic events into the same ingress contracts, with persistent simulation labeling and isolated credentials/data.
- **Replay:** Read-only reconstruction from recorded events; no commands are emitted to operational systems.

## Product outcomes

- A commander can identify the active incident, affected floors/zones, uncertainty, and pending decisions from one screen.
- A recommendation can be explained from its evidence, constraints, and algorithm/configuration version.
- A changed hazard updates impacted routes and mission dependencies, while preserving previous decisions in the record.
- Operators can reconstruct the incident chronology and distinguish observed, inferred, simulated, and manually entered facts.

## Product boundary

```text
FireVision product: adapters → validated event stream → fusion → BSM → assessment → QNX MOC/DMG → operator console + Black Box
External validation: Digital Incident Simulator → same adapter contract (synthetic identity and isolated environment)
```

## Success measures

Measure time to establish shared incident picture, time from validated hazard change to affected-mission review, missed/late event rate, recommendation explanation completeness, operator override rate with reason, and successful replay coverage. Establish baselines and thresholds through representative drills; do not claim improved responder outcomes without controlled field evidence.
