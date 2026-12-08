# FireVision Master Design Reference

**Document set:** FireVision Emergency Mission Orchestration Platform (EMOP)  
**Baseline:** 1.0 — Architecture frozen for implementation planning  
**Status:** Design baseline; safety-critical operational deployment requires hazard analysis, field validation, and jurisdictional approval.

This suite is the normative product and engineering reference for FireVision. Read documents in numerical order. Requirements use stable identifiers (`FR`, `NFR`, `ARCH`, `DATA`, and `UI`) so implementation and verification can trace decisions back to this baseline.

## Document order

1. [Project Constitution](01-project-constitution.md)
2. [Vision & Product Specification](02-vision-product-specification.md)
3. [Problem Analysis](03-problem-analysis.md)
4. [Functional Requirements](04-functional-requirements.md)
5. [Non-Functional Requirements](05-non-functional-requirements.md)
6. [Overall System Architecture](06-overall-system-architecture.md)
7. [Algorithm Design](07-algorithm-design.md)
8. [QNX Service Architecture](08-qnx-service-architecture.md)
9. [Building State Model](09-building-state-model.md)
10. [Dynamic Mission Graph](10-dynamic-mission-graph.md)
11. [Communication Architecture](11-communication-architecture.md)
12. [Data Models](12-data-models.md)
13. [UI/UX Specification](13-ui-ux-specification.md)
14. [Scenario Design](14-scenario-design.md)
15. [Video Storyboard](15-video-storyboard.md)
16. [Voice-over Script](16-voice-over-script.md)
17. [Development Roadmap](17-development-roadmap.md)

## Frozen architecture at a glance

FireVision is a real-time Emergency Mission Orchestration Platform. Its Mission Orchestration Core (MOC) runs on QNX and coordinates validated incident state, risk assessment, mission planning, resource assignment, and audit records. The Digital Incident Simulator is an external validation and demonstration event source; it is not a production subsystem and does not define the product. Production adapters ingest real, authorized sensor and building-system data through the same event contract.

```mermaid
flowchart LR
  Sources[Real sensors and authorized systems] --> Edge[Ingress adapters]
  Sim[Digital Incident Simulator\nvalidation/demo only] --> Edge
  Edge --> Fusion[Validation and sensor fusion]
  Fusion --> BSM[Building State Model]
  BSM --> Assess[Situation and risk assessment]
  Assess --> MOC[Mission Orchestration Core\nQNX]
  MOC --> Graph[Dynamic Mission Graph]
  Graph --> Dispatch[Operator-approved dispatch]
  MOC --> Audit[Append-only Black Box]
  MOC --> API[Presentation/API gateway]
  API --> UI[Command Center | Black Box | Guide]
```

## Controlled assumptions

- FireVision advises and coordinates; it does not independently command responders or actuate life-safety equipment in this baseline.
- The incident commander retains authority to approve, modify, hold, or cancel operational missions.
- QNX is the target for the deterministic MOC services. Web presentation and simulator components are not safety-critical QNX processes.
- The baseline supports multi-floor facilities, uncertain sensor data, intermittent connectivity, and explicit stale/degraded states.
- Numerical performance targets in NFRs are initial acceptance targets and must be confirmed against target hardware, workload, and safety case before operational use.

## Change control

Any change to system authority boundaries, QNX hosting, simulator separation, mission approval, safety behavior, or data contracts requires an architecture decision record and impact review across all 17 documents. Implementation must not silently reinterpret a requirement. Unresolved assumptions are tracked as open decisions in the relevant document and closed before field trials.
