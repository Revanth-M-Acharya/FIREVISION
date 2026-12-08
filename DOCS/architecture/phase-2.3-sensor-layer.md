# Phase 2.3 — Sensor Layer Specification

**Module:** `qnx/building-state/` (`firevision::building_state::SensorRegistry`, `RawSensorMeasurement`)  
**Traceability:** [09-building-state-model.md](../09-building-state-model.md) (Raw sensor state vs. derived zone state), [12-data-models.md](../12-data-models.md) (`Observation`)

## 1. Supported Sensor Types & Contracts

- **Types:** `ThermalCamera`, `RgbCamera`, `MmWaveRadar`, `SmokeDetector`, `TemperatureSensor`, `GasSensor`, `DoorSensor`, `MotionSensor`.
- **Health vs. Reading Quality:** `SensorHealthStatus` (`Online`, `Degraded`, `Offline`, `Faulted`, `Uncalibrated`) is tracked independently of `ReadingQuality` (`Valid`, `Suspect`, `OutOfRange`, `Stale`, `CalibrationExpired`, `Simulated`).
- **Calibration & Provenance:** Every `SensorRegistrationRecord` binds `CalibrationMetadata` (`calibration_version`, `expires_at`, `scale_factor`, `offset`, `valid`) and `ProvenanceKind`. Synthetic demo readings are automatically marked `ProvenanceKind::SyntheticDemo` / `ReadingQuality::Simulated`.
- **Bounded Intake:** `kMaxRegisteredSensors = 2048`, `kMaxStoredMeasurements = 4096`, `kMaxFramePayloadBytes = 65536`, with `(sensor_id, sequence)` deduplication.

## 2. Boundary with Phase 2.4+

No CV, image/radar perception, sensor fusion, or hazard inference is performed here; raw measurements are never treated as validated world truth.
