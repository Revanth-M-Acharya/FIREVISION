# Phase 5.3 — Virtual Sensor Simulator (`shared/simulation/virtual_sensors/`)

**Subphase:** 5.3 (Virtual Sensor Simulator)  
**Primary Headers:** [virtual_sensor_types.hpp](../../shared/simulation/include/firevision/simulation/virtual_sensors/virtual_sensor_types.hpp), [virtual_sensor_simulator.hpp](../../shared/simulation/include/firevision/simulation/virtual_sensors/virtual_sensor_simulator.hpp), [simulation.hpp](../../shared/simulation/include/firevision/simulation/simulation.hpp)  
**Sources:** [virtual_sensor_types.cpp](../../shared/simulation/src/virtual_sensors/virtual_sensor_types.cpp), [virtual_sensor_simulator.cpp](../../shared/simulation/src/virtual_sensors/virtual_sensor_simulator.cpp)

## 1. Architecture & Boundary Discipline

Phase 5.3 implements **software-only virtual versions of all 18 emergency sensor & telemetry modalities** inside [shared/simulation/](../../shared/simulation/CMakeLists.txt), strictly separated from hardware drivers and Digital Twin rendering:

- **Zero Hardware Coupling:** No ESP32, MQTT, serial, GPIO, udev, libusb, or physical camera/sensor SDKs. Every generated sample carries `simulated = true`, `sensors::SensorDataQuality::Simulated`, and `environment_tag = "SIMULATED"`.
- **Zero Digital Twin or Mission Coupling:** `shared/simulation/` maintains zero header or link dependencies on `shared/digital_twin/` and contains zero Phase 6 responder task/mission logic.

## 2. Supported Virtual Sensor Modalities (18 Types)

`VirtualSensorKind` (`kVirtualSensorKindCount = 18U`) covers:
`ThermalCamera`, `RgbCamera`, `Smoke`, `Temperature`, `Gas`, `CO`, `CO2`, `Humidity`, `Pressure`, `HeatDetector`, `FlameDetector`, `MmWaveRadar`, `MotionDetector`, `OccupancyCounter`, `DoorSensor`, `WindowSensor`, `ScbaTelemetry`, and `FirefighterBiometrics`.

Canonical bridging helpers `to_universal_sensor_type(...)` and `from_universal_sensor_type(...)` map directly to `sensors::UniversalSensorType`, while `VirtualSensorSimulator::register_from_facility(...)` provisions sensors from Phase 5.1 `ScenarioFacilitySnapshot` and `apply_event_effects_to_stimulus(...)` merges Phase 5.2 `SimulationWorldEffectsSnapshot` faults, fires, gas, door closures, power loss, and communications loss into physical room/responder stimulus inputs.

## 3. Channel, Fault & Telemetry Modeling

Every registered `VirtualSensorProfile` models all 12 required virtual sensor properties:
- **Noise:** Box-Muller Gaussian perturbation driven by `DeterministicPrng` (`noise_stddev`).
- **Delay:** Delayed release queue holding samples until `receive_time_ns >= event_time_ns + delay_ms` (`latency_ms`).
- **Packet Loss:** Deterministic drop probability (`packet_loss_rate`) plus severe RF fade cutoff (`<= -110.0 dBm`).
- **Calibration Drift & Reset:** Static bias (`calibration_bias_offset`) plus time-integrated `drift_rate_per_hour`, resettable via `reset_calibration_drift(...)`.
- **Random Error / Glitch:** Configurable signed magnitude spikes (`random_error_rate`, `random_error_magnitude`).
- **False Positives & False Negatives:** Configurable false-trigger (`false_positive_rate`) and missed-detection (`false_negative_rate`) rates relative to ground-truth hazard state.
- **Signal Strength (RSSI):** Nominal `signal_strength_dbm`, attenuated dynamically by smoke density and silenced on zone comms loss (`-120.0 dBm`).
- **Battery Drain:** Time-based and per-sample drain for non-AC sensors leading to deterministic offline transitions at `0%`.
- **Offline State:** Explicit `online` / `faulted` toggles plus event-driven sensor/camera failure, AC power failure, and zone comms blackout handling.
- **Sampling Frequency:** Deterministic per-sensor `sampling_hz` period gating.
- **Confidence Estimation:** Dynamic `[0.05, 1.0]` score combining RF signal health, battery reserve, calibration drift, noise, and fault/false-detection indicators.

## 4. Integration & Thread Safety

- Optional non-owning `events::EventBus*` emission (`SupportedEventKind::SensorUpdated` with `environment=SIMULATED`).
- Single-owner, non-copyable (`mutex_`-guarded) manager; out-of-line copy operations on `VirtualEnvironmentStimulus` and `VirtualSensorValidationReport`. Verified clean under C++20 `ASan+UBSan`, `TSan`, Clang Static Analyzer, and macOS `leaks`.
