# 08 — QNX Service Architecture

## Purpose and scope

The Mission Orchestration Core runs on QNX as a set of small, supervised services with bounded interfaces and explicit resource budgets. The production target QNX release, board, toolchain, filesystem, IPC mechanism, and certification profile are deployment decisions that must be recorded before implementation qualification; this document does not imply a certification claim.

## Services

| Service | Function | Failure behavior |
|---|---|---|
| `moc-state` | Own mission lifecycle and authoritative versions | Restart from journal/checkpoint; publish unavailable until consistency restored |
| `moc-planner` | DMG construction, feasibility and bounded recomputation | Reject incomplete result; retain last committed graph and mark stale |
| `moc-policy` | Evaluate approval, role and safety constraints | Fail closed for protected actions |
| `moc-dispatch` | Idempotent dispatch envelope and acknowledgement state | Queue bounded retry; surface unknown delivery; never duplicate intent |
| `moc-audit-client` | Durable append requests and sequence confirmation | Gate consequential state transition if required audit durability absent |
| `moc-health` | Heartbeat, resource, queue and clock health | Supervisor raises degraded state |

## Process isolation and scheduling

Assign each process a least-privilege identity, restricted filesystem access, bounded IPC endpoints, explicit memory/CPU/stack limits, and restart policy. Prioritize core state and dispatch acknowledgement handling over non-critical diagnostics and UI projections. Choose priorities and budgets from measured worst-case execution time and target workload; document them in the deployment profile. Avoid unbounded allocation, blocking network calls, and unbounded queues in time-sensitive services.

## IPC contract

Messages are length-bounded, versioned, authenticated where crossing trust boundaries, and include correlation ID, deadline/expiry, origin, and state version. Use request/reply for commands requiring a committed result and publish/subscribe for state notifications. IPC timeout is an explicit failure, never implicit success. Validate all message fields at the receiving service. Queue overflow produces observable backpressure and a metric/event.

## Persistence and recovery

Journal mission decisions, dispatch idempotency keys, and committed state version before acknowledging durable completion. Checkpoints accelerate recovery but are verified against journal sequence and hash. Startup enters `recovering`; dispatch remains disabled until state integrity, clock, configuration version, and audit continuity are confirmed. On uncertain delivery after restart, query the endpoint or require operator reconciliation rather than blind resend.

## Supervision and health

The supervisor monitors heartbeat deadline, process exit, memory/CPU budget, queue saturation, and restart storm. Repeated failure opens a circuit and declares service degraded. Health states are `starting`, `healthy`, `degraded`, `recovering`, and `failed`; dependencies propagate degradation to the operator view. Logs are structured and do not contain secrets or unnecessary personal data.

## Build and release controls

Pin the QNX SDP/toolchain, compiler options, libraries, and build image. Generate an SBOM; sign artifacts; retain source revision, build provenance, configuration schema version, and test evidence. Promote the same artifact through test and deployment environments. Target-specific timing analysis, static analysis, fault injection, and resource measurements are release gates.
