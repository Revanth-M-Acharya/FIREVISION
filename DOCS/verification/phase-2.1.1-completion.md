# Phase 2.1.1 — Building Identity Completion Report

## Objective
Establish the stable identity and static metadata for one building using existing domain, geometry, units, time, validation, and serialization abstractions.

## Scope
`BuildingIdentity`, `BuildingClassification`, `SiteMetadata`, `ReferenceFrameMetadata`, `ValueProvenance`, `BuildingIdentityValidator`, and `BuildingIdentitySerializer` under `qnx/building-state/`.

## Out of scope
Floors, rooms, infrastructure, zones, graph topology, dynamic occupants, sensors, hazards, runtime state manager, persistence service, UI, and external integrations.

## Implementation tasks
- Defined `BuildingIdentity` and supporting value types in `qnx/building-state/include/firevision/building_state/building_identity.hpp`.
- Implemented `BuildingIdentityValidator` (`validation::Validator<BuildingIdentity>`) and `BuildingIdentitySerializer` (`serialization::BinarySerializer` + `Deserializer`) in `qnx/building-state/src/building_identity.cpp`.
- Linked required `shared/*` targets in `qnx/building-state/CMakeLists.txt` without modifying frozen layers.

## Expected deliverables
- Building identity model, validator, and versioned serializer (`qnx/building-state/`).
- Focused unit tests (`tests/unit/phase2_1_1_building_identity_test.cpp`).
- Architecture and traceability documentation (`DOCS/architecture/phase-2.1.1-building-identity.md`).

## Development checklist
- Preserved frozen naming, dependency direction, and `shared/domain/` isolation.
- Used `domain::ids::BuildingId`, `geometry::WorldCoordinate`, `units::Distance`, and `time::Timestamp` (no raw ambiguous units).
- Defined explicit invalid/missing metadata rejection and value-oriented equality.
- No unapproved external dependencies introduced.

## Testing checklist
- Valid construction & `to_domain_building()` conversion.
- Required-field rejections (`BuildingId{0}`, empty name, `Unspecified` classification, empty `site_id`, `declared_floor_count == 0`, empty `source_id`, `NaN` origin).
- Optional-field behavior (empty address/city/postal code allowed).
- Identity vs. value equality semantics.
- Boundary checks (128-byte name valid, 129-byte rejected).
- Binary serialization round-trip and malformed input rejection (truncated, wrong magic, unsupported major version).

## Verification checklist
- `./tools/verify-phase0.sh`: Passed on macOS host (`AppleClang 21.0.0`, `cmake`), including `7/7` CTest suites (`phase0_foundation_test`, `phase1_logger_test`, `phase1_config_test`, `phase1_ipc_and_services_test`, `phase1_5_architecture_test`, `phase1_6_foundation_test`, `phase2_1_1_building_identity_test`) and `Units -> Geometry -> Domain` dependency isolation.
- QNX SDP 8.0 target build (`qnx-sdp8-aarch64`): **OPEN GATE (NOT RUN)** — QNX SDP 8.0 toolchain unavailable on this macOS host.

## Documentation updates required
- Added `DOCS/architecture/phase-2.1.1-building-identity.md` and `DOCS/verification/phase-2.1.1-completion.md`.

## Success criteria
Building identity is unambiguous, validated, versioned-serializable through existing mechanisms, documented, and all host-side gates pass. QNX target build remains an open gate pending QNX SDP 8.0 host availability.

## Git commit policy
Committed on `phase-2.1.1/building-identity` only after all local build, test, dependency, link, and hygiene gates passed. Not pushed to remote.
