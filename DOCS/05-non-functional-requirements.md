# 05 — Non-Functional Requirements

Targets below are initial engineering acceptance targets for a declared reference deployment. Re-baseline with measured target hardware and hazard analysis before operational release.

| ID | Quality | Requirement / target | Verification |
|---|---|---|---|
| NFR-001 | Timeliness | In the reference workload, valid event receipt to operator-visible state update shall be ≤1 s at p95 and ≤2 s at p99, excluding source transport delay. | Load test |
| NFR-002 | Replanning | A bounded affected-subgraph update shall complete ≤2 s at p95 for the reference building and graph size. | Load test |
| NFR-003 | Availability | Operational profile target is ≥99.9% monthly service availability, excluding approved maintenance; degraded behavior remains explicit. | Analysis/ops evidence |
| NFR-004 | Durability | Acknowledged audit events shall survive process restart and recoverable power interruption; configured RPO and storage media assumptions shall be documented per site. | Fault test |
| NFR-005 | Determinism | Identical ordered inputs, configuration, and algorithm version shall produce identical core state transitions and recommendations. | Replay test |
| NFR-006 | Safety | Unknown, stale, invalid, or conflicting critical evidence shall never be represented as confirmed safe. | Hazard test |
| NFR-007 | Security | All services shall authenticate peers, authorize every action, use least privilege, and protect data in transit and at rest with approved mechanisms. | Security assessment |
| NFR-008 | Auditability | Every consequential recommendation and action shall link to immutable inputs, actor, timestamps, policy/model versions, and resulting state version. | Trace audit |
| NFR-009 | Recovery | Restart and network recovery shall detect duplicate/out-of-order input and converge without duplicate mission dispatch. | Fault injection |
| NFR-010 | Capacity | The reference profile shall be published with buildings, floors, zones, event rate, concurrent users, and retention; capacity tests shall exceed the declared peak by 2×. | Load test |
| NFR-011 | Usability | In a representative evaluation, at least 90% of trained operators shall correctly identify active incident, selected floor, critical uncertainty, and pending approval within 30 seconds. | Human factors |
| NFR-012 | Accessibility | Critical state shall not rely on color alone; keyboard focus, scalable text, and contrast shall meet the project accessibility baseline. | Inspection/test |
| NFR-013 | Maintainability | Interfaces shall be versioned; configuration and algorithm versions shall be traceable; services shall expose health and structured logs. | Inspection |
| NFR-014 | Portability | The MOC shall build and execute on the declared QNX target image and toolchain; non-QNX presentation components remain separately deployable. | Build/deploy test |
| NFR-015 | Privacy | Collection and retention shall be minimized; personal data shall be purpose-limited, access-controlled, and removable where legal policy requires without corrupting audit integrity. | Privacy review |
| NFR-016 | Resource bounds | Each QNX service shall declare CPU, memory, stack, file descriptor, queue, and restart limits; overload behavior shall be bounded and observable. | Stress test |

## Availability and degraded service

The system shall continue to display last-known data with an explicit age and degradation banner when a feed is lost. Mission creation or dispatch dependent on unavailable critical state shall be held according to configured safety policy. Recovery shall not erase history or silently replay a stale action.

## Measurement profile

Before performance claims, publish target CPU/memory, QNX version, storage, network topology, event mix, building complexity, graph size, user count, and test duration. Report percentiles and loss/error counts, not averages alone.
