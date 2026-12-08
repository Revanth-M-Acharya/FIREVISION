# Phase 2.1.1 — Building Identity Specification

**Module:** `qnx/building-state/` (`firevision::building_state::BuildingIdentity`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (Spatial hierarchy `Site → Building`, map revision & provenance), [12-data-models.md](../12-data-models.md) (`MapRevision`, `Incident` building reference)

## 1. Model Fields and Invariants

| Field | Type | Required | Invariant |
|---|---|---|---|
| `id` | `domain::ids::BuildingId` | Yes | Non-zero (`id.is_valid()`) |
| `name` | `std::string` | Yes | Non-empty, `<= 128` bytes |
| `classification` | `BuildingClassification` | Yes | Not `Unspecified` |
| `site.site_id` | `std::string` | Yes | Non-empty, `<= 128` bytes |
| `site.street_address`, `city`, `postal_code` | `std::string` | Optional | Each `<= 128` bytes |
| `reference_frame.frame` | `geometry::CoordinateFrame` | Yes | Valid frame enum (default `Building`) |
| `reference_frame.world_origin` | `geometry::WorldCoordinate` | Yes | Finite `x, y, z` coordinates (meters) |
| `reference_frame.elevation_offset` | `units::Distance` | Yes | Finite distance (meters) |
| `declared_floor_count` | `std::uint32_t` | Yes | `>= 1` |
| `provenance` | `ValueProvenance` | Yes | Non-empty `source_id` (`<= 128` bytes), `kind != Unspecified`, `recorded_at`, `map_revision` |

## 2. Identity vs. Value Equality

- `same_identity(other)` returns `true` iff both `BuildingId`s are valid and equal.
- `operator==` / `operator!=` compare all static metadata, reference frame, and provenance fields.

## 3. Serialization Contract

- `BuildingIdentitySerializer` implements `serialization::BinarySerializer` and `serialization::Deserializer`.
- Wire header: magic `0x46564249` (`"FVBI"`) + `ContractVersion{1, 0, 0}`.
- Rejects truncated buffers, wrong magic, unsupported major versions, oversized strings, and invalid enum values without throwing or partial mutation.
