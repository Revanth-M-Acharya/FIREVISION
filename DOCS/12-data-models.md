# 12 — Data Models

These are logical contracts. Physical storage, wire encoding, and retention are deployment decisions; schemas must be version-controlled from one source of truth.

| Entity | Key fields | Integrity rules |
|---|---|---|
| Incident | incident_id, site_id, building_id, status, opened_at, commander_id, environment | Environment immutable; close is an event |
| Observation | event_id, source_id, event/receive time, target_id, measurement, unit, quality, provenance | Immutable; deduplicate by source/event |
| Evidence | evidence_id, observation_ids, method, confidence, conflict, created_at | Derived evidence links inputs and method version |
| MapRevision | revision_id, building_id, coordinate system, entities, approver, effective time | Immutable after approval |
| BSMEntityState | entity_id, value, state label, confidence, freshness, evidence IDs, version | Unknown/stale/conflict cannot imply safe |
| Mission | mission_id, incident_id, intent, status, priority, location, assignee, graph version | Lifecycle transitions validated |
| MissionDependency | from_id, to_id, type, rationale, constraint version | Prerequisite graph is acyclic |
| Resource | resource_id, type, capabilities, availability, location, last update | Assignment requires fresh capability/status |
| Decision | decision_id, actor, action, reason, target, BSM/graph versions, time | Immutable and authorized at action time |
| DispatchAttempt | attempt_id, mission_id, idempotency key, endpoint, status, acknowledgement | Unique key prevents duplicate intent |
| AuditEvent | sequence, type, subject, actor/source, times, payload hash, previous hash | Append-only, integrity-verifiable |

## Common conventions

IDs are unique in tenant/site scope and never reused. Timestamps are UTC RFC 3339 with source clock quality. Quantities include units. Null means absent; it does not mean unknown or unavailable. Derived fields declare algorithm and configuration versions.

## Audit and replay

The event journal is authoritative for history. BSM, DMG, and UI read models are rebuildable projections. Journal entries include canonical payload hash, sequence, actor/source, and causation/correlation links. Corrections append compensating events. Privacy retention may redact or erase approved personal fields while preserving integrity metadata as policy permits.

## Illustrative observation

```json
{
  "event_id": "evt-01J-example",
  "event_type": "sensor.heat_observation",
  "schema_version": "1.0",
  "source_id": "sensor-floor-03-east-12",
  "source_class": "building_sensor",
  "site_id": "site-01",
  "building_id": "building-a",
  "event_time": "2026-12-05T12:00:00Z",
  "receive_time": "2026-12-05T12:00:00.120Z",
  "sequence": 1842,
  "quality": {"status": "valid", "clock": "synchronized"},
  "payload": {"target_id": "zone-03-east", "value": 68.2, "unit": "Cel"},
  "environment": "validation"
}
```

Values are fictional and establish no operational thresholds. Retention is site policy with legal and privacy approval. Separate telemetry, decision records, personal information, and demo data; audit access to sensitive records and exports.
