# 17 — Development Roadmap

Stages are exit-criteria driven. Calendar estimates follow staffing and target hardware confirmation. Safety, security, and traceability run throughout.

## Stage 0 — Baseline and assurance plan

Freeze architecture and terminology; create decision and hazard logs, threat model, requirements trace matrix, QNX target profile, data classification, and validation strategy. **Exit:** owners assigned; prototype scope separated from operational release.

## Stage 1 — Contracts and foundation

Version schemas; establish build/release pipeline, identity, environment separation, telemetry, synthetic fixtures, and service scaffolding. **Exit:** compatibility tests pass; simulator isolated; reproducible build exists.

## Stage 2 — Core state and audit

Implement ingress validation, deduplication, event journal, map model, BSM snapshots/deltas, freshness, and deterministic replay. **Exit:** duplicate, late, conflicting, stale, restart, and audit failure behavior verified.

## Stage 3 — QNX MOC and mission graph

Implement bounded QNX services, policy checks, route feasibility, DMG lifecycle, resource conflict handling, human approval, idempotent stub dispatch, and recovery. **Exit:** target build and resource profile complete; fault/replay evidence meets requirements.

## Stage 4 — Operator experience

Build synchronized 3D and 2D Command Center, mission interaction, Black Box search/replay, and Guide. **Exit:** UI acceptance, role controls, accessibility, usability, and scenario criteria complete.

## Stage 5 — Integrated validation and demo

Run scenario and fault variants; verify labels, provenance, audit replay, reset, and video evidence. **Exit:** claims map to evidence; simulator cannot reach production endpoints or data.

## Stage 6 — Controlled site pilot readiness

Integrate approved sources in shadow/read-only mode; validate map and clock quality; perform hazard, security, privacy, human-factors, recovery, and operational exercises. **Exit:** independent reviews closed, site authority approves, runbooks/rollback tested. Dispatch stays disabled until separately approved.

## Stage 7 — Operational release and sustainment

Promote signed artifacts, monitor field performance and near misses, manage policy/model/map versions, conduct drills, and maintain incident response and vulnerability processes.

## Workstreams

| Workstream | Deliverables |
|---|---|
| Core/QNX | Contracts, deterministic MOC, resource budgets, recovery evidence |
| Data/integration | Adapters, schema registry, map onboarding, source quality profiles |
| Safety/security | Hazard log, threat model, assurance case, access model, release gates |
| UI/human factors | Three pages, task tests, accessibility evidence, operator material |
| Validation | Scenario fixtures, replay/fault suite, performance profile, demo evidence |
| Operations | Deployment profile, monitoring, recovery, incident and change runbooks |

Every stage exit maps to requirement IDs and evidence. Hackathon completion is not production readiness; operational status requires Stage 6 gates and jurisdictional approval.
