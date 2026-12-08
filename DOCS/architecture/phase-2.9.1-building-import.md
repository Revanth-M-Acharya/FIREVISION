# Phase 2.9.1 — Building Import Pipeline

## Overview

Phase 2.9.1 replaces code-only construction of `StaticBuildingModel` instances with a deterministic, validated **Building Import Framework** inside `qnx/building-state`.

All components stay strictly inside the frozen `qnx/building-state` service layer and reuse Phase 0/1/2 foundations (`ContractVersion`, `StaticBuildingValidator`, `StaticBuildingDigitalModelFactory`, `WorldStateManager`, and `TimeProvider`).

## Components Implemented

- `qnx/building-state/src/json_reader.hpp`, `qnx/building-state/src/json_reader.cpp` — self-contained internal JSON parser using C++ standard library only (zero external third-party dependencies). Preserves key order (`std::vector<std::pair<std::string, JsonValue>>`) for deterministic traversal.
- `qnx/building-state/include/firevision/building_state/building_importer.hpp`, `qnx/building-state/src/building_importer.cpp`:
  - `ImportFormat`: `Json`, `Ifc`, `Bim`, `Cad`, `Dxf`
  - `ImportStatistics`: per-entity imported counts (`floors_imported`, `rooms_imported`, `corridors_imported`, `doors_imported`, `windows_imported`, `staircases_imported`, `elevators_imported`, `exits_imported`, `zones_imported`), `graph_nodes`, `graph_edges`, `warning_count`, `error_count`, `import_duration`
  - `ImportReport`: `source_name`, `format`, `schema_version`, `issues`, `statistics`, `is_valid()`
  - `ImportException`: `std::runtime_error` subclass carrying `errors::ErrorContext` and `ImportReport`
  - `BuildingImportResult`: `success`, `std::optional<StaticBuildingDigitalModel> digital_model`, `report`
  - `ImportValidator`: delegates static model domain, geometry, and graph checks to `StaticBuildingValidator`
  - `IBuildingFormatImporter` + unsupported format placeholders (`IfcImporterPlaceholder`, `BimImporterPlaceholder`, `CadImporterPlaceholder`, `DxfImporterPlaceholder`)
  - `BuildingImporter`: entry points `import_json_string`, `import_json_file`, `import_with_format`, `import_json_file_or_throw`, `import_into_world_manager`

## Pipeline

```text
building.json
  -> JSON Syntax Parsing (detail::parse_json)
  -> Schema Version & Field Validation (kBuildingImportSchemaVersion = 1.0.0)
  -> Domain Validation (StaticBuildingValidator)
  -> Geometry Validation (StaticBuildingValidator)
  -> Graph Validation (StaticBuildingValidator)
  -> Digital Model Construction (StaticBuildingDigitalModelFactory::create)
  -> StaticBuildingDigitalModel
  -> Optional WorldStateManager Initialization (import_into_world_manager)
```

## Versioning & Compatibility

- Current schema contract: `kBuildingImportSchemaVersion = 1.0.0`.
- `ContractVersion::is_forward_compatible_with` enforces matching major version (`1.x.x`) while permitting minor/patch schema evolution. Major version mismatches fail fast with `IMP-SCH-COMPAT`.
- Floors, rooms, and zones are sorted deterministically by ID so identical inputs produce identical `StaticBuildingDigitalModel` topology and graph node/edge counts.

## QNX & Toolchain Notes

- Uses standard C++ only (no Linux-only APIs, no Windows APIs, no external JSON packages).
- Compatible with C++17 (active root `CMakeLists.txt` setting) and C++20 for QNX SDP 8.0 targets.
