# 11 — Communication Architecture

All service links use authenticated, versioned contracts with explicit timeout, freshness, ordering, idempotency, and error semantics. Network delivery is not application acknowledgement. Operational commands are separated from telemetry and require authorization and audit.

| Flow | Pattern | Contract behavior |
|---|---|---|
| Source to ingress | Adapter stream/API | Authenticate, normalize, preserve source envelope, deduplicate |
| Ingress to core | Bounded event publish | Schema, sequence, timestamps, quality, provenance |
| Core commands | Request/reply IPC | Correlation ID, deadline, explicit commit/failure |
| BSM/DMG updates | Ordered deltas and snapshots | Versioned; detect gaps and request resync |
| MOC to dispatch | Command envelope | Approval proof, idempotency key, expiry, target/version |
| Dispatch to MOC | Acknowledgement events | Distinguish accepted, delivered, acknowledged, rejected, unknown |
| Gateway to UI | Authenticated subscription/read API | Role-filtered read models; reconnect and resnapshot |
| Simulator to ingress | Synthetic-source adapter | Demo identity, environment marker, scenario clock |

## Canonical event envelope

Required fields: event_id, event_type, schema_version, source_id, source_class, site_id, building_id, event_time, receive_time, sequence, correlation_id, causation_id, quality, payload, payload_hash, environment. Environment distinguishes operational, test, and demo. Sensitive fields are minimized and access-labeled.

## Delivery, ordering, and time

Telemetry supports at-least-once delivery with consumer idempotency. Ordering is guaranteed only within a declared source partition; cross-source order retains timestamps and correlation windows. Commands have bounded expiry and idempotency keys. An uncertain dispatch outcome is delivery_unknown and requires reconciliation. Store event and receive times in UTC with source clock quality; detect skew and clock rollback. If clock quality degrades, freshness and ordering judgments degrade too.

## Versioning and security

Prefer additive schema evolution. Breaking changes require a new major version, compatibility matrix, migration plan, and replay tests. Unknown critical event types are quarantined. Authenticate services and users, authorize by role/site/action, encrypt links, rotate keys, and reject replay outside configured windows. Record connection, authorization, schema, queue, lag, loss, retry, and acknowledgement metrics. Bound queues and rate-limit trust boundaries.
