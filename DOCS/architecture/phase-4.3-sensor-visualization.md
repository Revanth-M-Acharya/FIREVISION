# Phase 4.3 — Live Sensor Visualization Architecture

Status: **Implemented and Locally Verified (Host C++17 & C++20 ASan+UBSan+TSan)**
Architecture Blueprint: [phase-4-architecture-freeze.md](../development/phase-4-architecture-freeze.md)
Verification Summary: See [phase-4.3-completion.md](../verification/phase-4.3-completion.md)

---

## 1. Scope & Responsibilities

Phase 4.3 implements **`SensorVisualizer`** (`shared/digital_twin/visualizers`) implementing `sensors::ISensorBusSubscriber` to render all **25 Phase 3 `UniversalSensorType` modalities** in real time:

- **Direct Event Bus & Registry Synchronization:** Subscribes to `SensorEventBus` (`on_sensor_event`) and ingests static/updated `UniversalSensorDescriptor` snapshots plus battery/RSSI telemetry links (`update_telemetry_link`).
- **25-Modality Visual Mapping:** Maps every modality (`Smoke`, `Temperature`, `CO`, `CO2`, `Heat`, `Flame`, `Radar`, `ThermalCamera`, `RgbCamera`, `Motion`, `Occupancy`, `Door`, `Window`, `Water`, `Pressure`, `Humidity`, `Gas`, `Sprinkler`, `FireAlarm`, `ManualSwitch`, `Power`, `UPS`, `Elevator`, `HVAC`, `Ventilation`) to typed glyph shapes (`Circle`, `Diamond`, `Triangle`, `Hexagon`, `CameraCone`, `RadarArc`, `PortalBadge`).
- **Alarm Blinking, Offline Watchdog & Epistemic Safety:** Modulates active alarm glyphs smoothly via `blink_phase`, flags comms watchdog timeouts (`evaluate_offline_timeouts`), and enforces `LayerManager::apply_epistemic_override` so `Unknown`/`Stale`/`Faulted` sensors never render green/safe.
- **Scale & Performance:** Renders `1,200` active sensors into `SensorVisualizationFrame` meshes and telemetry readout labels in `< 0.8 ms` (`786,667 ns`) under C++17 `-O2`.

---

## 2. File Manifest

| File | Role |
| :--- | :--- |
| [sensor_visualizer.hpp](../../shared/digital_twin/include/firevision/digital_twin/visualizers/sensor_visualizer.hpp) / [.cpp](../../shared/digital_twin/src/visualizers/sensor_visualizer.cpp) | `SensorVisualizer`, `SensorVisualState`, `SensorVisualizationFrame`, `SensorGlyphShape`, `SensorCommsLinkStatus` |
| [digital_twin.hpp](../../shared/digital_twin/include/firevision/digital_twin/digital_twin.hpp) & [CMakeLists.txt](../../shared/digital_twin/CMakeLists.txt) | Exposes and builds `sensor_visualizer` in `firevision_digital_twin` |
| [phase4_3_sensor_visualizer_test.cpp](../../tests/unit/phase4_3_sensor_visualizer_test.cpp) & [CMakeLists.txt](../../tests/unit/CMakeLists.txt) | 25-modality, alarm-blink, timeout, 1,200-sensor scale, and 4-thread stress verification |
