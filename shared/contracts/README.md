# Shared Contracts (`shared/contracts/`)

**Owner:** Data/Integration & Core/QNX Workstreams  
**Phase Status:** Phase 0 boundary only; versioned schemas begin in Phase 1 (`DOCS/11-communication-architecture.md`, `DOCS/12-data-models.md`).

## Contract Rules

1. **Explicit Versioning:** Every event, command, snapshot, and IPC envelope carries an explicit schema version.
2. **Provenance & Freshness:** Consequential messages include source identity, `event_time`, `receive_time`, confidence, rule/model version, and simulated-vs-operational provenance tags.
3. **Bounded Payloads:** IPC messages targeting QNX core services must have explicit maximum sizes, correlation IDs, and deadlines/expiries.
4. **Simulator Parity Without Trust Bleed:** The Digital Incident Simulator (`simulator/`) uses the same ingress contract as real adapters, but carries isolated synthetic identity and environment tags.
5. **Compatibility Gate:** Breaking contract changes require a version bump, ADR review, and contract test updates under `tests/contract/`.
