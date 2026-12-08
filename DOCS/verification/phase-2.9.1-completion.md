# Phase 2.9.1 Verification — Building Import Pipeline

**Branch:** `phase-2.9.1/building-import-pipeline`
**Status:** Host-only checks passed (22/22 CTest targets); QNX SDP 8.0 target compilation remains an open gate on macOS.

## Gate Results (`./tools/verify-phase0.sh`)

| Check | Result | Notes |
| --- | --- | --- |
| Secret / credential / IDE scan | PASS | No forbidden files |
| Markdown relative links | PASS | All relative links resolve |
| Units -> Geometry -> Domain isolation | PASS | Layer boundaries intact |
| Plain CMake silent host fallback rejection | PASS | Host opt-in guard active |
| Host-only CMake build (`AppleClang 21.0.0`, strict `-Werror`) | PASS | Zero warnings / zero errors |
| CTest suite | PASS | 22/22 passed (100%, 7.85s) |
| QNX SDP 8.0 (`QNX_HOST` / `QNX_TARGET` / `qcc`) | OPEN GATE (NOT RUN) | Toolchain unavailable on macOS host |

## Phase 2.9.1 Test Coverage (`phase2_9_1_building_import_test`)

Tested against synthetic fixture `tests/fixtures/synthetic_building_v1.json`:

1. Valid `building.json` import producing `StaticBuildingDigitalModel`, `ImportReport`, and populated `ImportStatistics`.
2. Deterministic repeated loading yielding identical floor/room counts and graph topology.
3. Schema versioning: minor version `1.2.0` accepted, major version `2.0.0` rejected (`IMP-SCH-COMPAT`).
4. Human-readable syntax (`IMP-JSON-001`) and missing-field diagnostics, plus `ImportException` thrown by `import_json_file_or_throw`.
5. Domain validation failure detected via `ImportValidator`.
6. Direct `WorldStateManager` construction via `import_into_world_manager`.
7. Format placeholder behaviour (`IfcImporterPlaceholder`, `BimImporterPlaceholder`, `CadImporterPlaceholder`, `DxfImporterPlaceholder`) reporting `IMP-FMT-UNSUPPORTED`.

## Open Gate

- Full QNX SDP 8.0 target cross-compilation (`qcc`/`q++`) remains deferred until executed on a host with QNX SDP 8.0 installed.
