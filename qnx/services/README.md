# QNX Services (`qnx/services/`)

**Phase Status:** Directory boundary established in Phase 0; service implementations begin in Phase 1 / Stage 3 (`DOCS/08-qnx-service-architecture.md`, `DOCS/17-development-roadmap.md`).

Planned native C++ QNX services by bounded responsibility:

| Service | Responsibility | Failure Behavior |
|---|---|---|
| `moc-state` | Mission lifecycle state & authoritative versions | Restart from journal/checkpoint; publish unavailable until consistent |
| `moc-planner` | Dynamic Mission Graph (DMG) construction & bounded recomputation | Reject incomplete result; retain last committed graph and mark stale |
| `moc-policy` | Approval, role, and safety constraint evaluation | Fail closed for protected actions |
| `moc-dispatch` | Idempotent dispatch envelope & acknowledgement state | Bounded retry; surface unknown delivery; never duplicate intent |
| `moc-audit-client` | Durable append requests & sequence confirmation | Gate consequential state transition if required audit durability absent |
| `moc-health` | Heartbeat, resource, queue, and clock health | Supervisor raises degraded state |

Every service added in later phases must define its owner, inputs/outputs, IPC contract version, resource bounds, health states, and failure behavior before implementation.
