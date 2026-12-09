# Building Import Pipeline Guide

**Module:** `qnx/building-state`  
**Headers:** [building_importer.hpp](../../qnx/building-state/include/firevision/building_state/building_importer.hpp)  
**Implementation:** [building_importer.cpp](../../qnx/building-state/src/building_importer.cpp), [json_reader.cpp](../../qnx/building-state/src/json_reader.cpp)

## 1. Overview

The Building Import Pipeline replaces manual code-only topology assembly with a deterministic, schema-versioned import framework rooted in JSON (`ImportFormat::Json`), alongside typed extension placeholders for future formats (`Ifc`, `Bim`, `Cad`, `Dxf`).

## 2. Import Pipeline Stages

```mermaid
flowchart LR
  Input["building.json / JSON string"] --> Parse["1. Deterministic JSON Parser\n(Order-preserving std C++ reader)"]
  Parse --> Schema["2. Schema & Contract Check\n(kBuildingImportSchemaVersion = 1.0.0)"]
  Schema --> Domain["3. Domain Validation\n(StaticBuildingValidator)"]
  Domain --> Geom["4. Geometry Validation\n(StaticBuildingValidator)"]
  Geom --> Graph["5. Graph Validation\n(StaticBuildingValidator)"]
  Graph --> Model["6. Digital Model Construction\n(StaticBuildingDigitalModelFactory::create)"]
  Model --> WSM["7. WorldStateManager Init\n(import_into_world_manager)"]
```

Every stage feeds an aggregated `ImportReport` (`source_name`, `format`, `schema_version`, `issues`, `statistics`, `is_valid()`). Errors abort downstream model construction cleanly rather than leaving partial building graphs.

## 3. Core Types

- **`BuildingImporter`:**
  - `import_json_string(json, source_name)` -> `BuildingImportResult`
  - `import_json_file(file_path)` -> `BuildingImportResult`
  - `import_with_format(format, input_path)` -> `BuildingImportResult`
  - `import_json_file_or_throw(file_path)` -> `StaticBuildingDigitalModel` (throws `ImportException`)
  - `import_into_world_manager(file_path, manager, options)` -> `BuildingImportResult`
- **`BuildingImportResult`:** Contains `success`, `std::optional<StaticBuildingDigitalModel> digital_model`, and `ImportReport report`.
- **`ImportValidator`:** Delegates domain, coordinate-frame geometry, and egress connectivity graph validation to `StaticBuildingValidator`.
- **`ImportException`:** `std::runtime_error` subclass carrying `errors::ErrorContext` and the full structured `ImportReport`.
- **`ImportStatistics`:** Tracks per-entity imported counts (`floors_imported`, `rooms_imported`, `corridors_imported`, `doors_imported`, `windows_imported`, `staircases_imported`, `elevators_imported`, `exits_imported`, `zones_imported`), `graph_nodes`, `graph_edges`, `warning_count`, `error_count`, and `import_duration`.

## 4. Schema Versioning & Backward Compatibility

- Current contract version: `kBuildingImportSchemaVersion{1U, 0U, 0U}`.
- Checked using `ContractVersion::is_forward_compatible_with`: compatible minor/patch additions (`1.x.x`) succeed cleanly; major version mismatches reject immediately with human-readable error code `IMP-SCH-COMPAT`.
- Floors, rooms, and zones are sorted deterministically by ID before topology indexing so identical inputs always yield identical graph node/edge assignments across platforms.

## 5. Placeholder Format Adapters (`IBuildingFormatImporter`)

Only `ImportFormat::Json` is operationally enabled in Phase 2.9. The following placeholders implement `IBuildingFormatImporter` to reserve future integration seams without external SDK dependencies:
- `IfcImporterPlaceholder` (`ImportFormat::Ifc`)
- `BimImporterPlaceholder` (`ImportFormat::Bim`)
- `CadImporterPlaceholder` (`ImportFormat::Cad`)
- `DxfImporterPlaceholder` (`ImportFormat::Dxf`)
