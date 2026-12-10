# Phase 3.1 — Universal Sensor Framework

**Module:** `shared/sensors/` (`firevision_sensors`, namespace `firevision::sensors`)  
**Upstream Layer Dependencies:** `core`, `config`, `logger`, `domain`, `geometry`, `units`, `time`, `events`, `interfaces`, `serialization`, `validation`, `diagnostics`  
**Downstream Dependency Isolation:** Zero dependencies on `qnx/*`, `gateway/*`, `frontend/*`, or `simulation/*` (see [dependency-graph.md](dependency-graph.md)).

---

## 1. Architecture Design & Folder Structure

Phase 3.1 establishes a unified, modular sensor substrate across all 25 building, environmental, hazard, vision/radar, life-safety, and utility sensor families required by Phase 3 fusion and AI engines.

```text
shared/sensors/
├── CMakeLists.txt
├── include/firevision/sensors/
│   ├── sensor_types.hpp            # 25 UniversalSensorType enums, descriptors, stats, samples
│   ├── sensor_interface.hpp        # SensorLifecycle, ISensor, ManagedSensor RAII device
│   ├── sensor_validation.hpp       # SensorValidator, SensorValidationIssue, summary
│   ├── sensor_factory.hpp          # SensorFactory, SensorCreationSpec, extensible creators
│   ├── sensor_registry.hpp         # UniversalSensorRegistry (shared_mutex indexed queries)
│   ├── sensor_event_publisher.hpp  # ISensorEventPublisher, EventBusSensorPublisher
│   ├── sensor_configuration.hpp    # SensorFrameworkConfig, SensorConfigLoader
│   ├── sensor_serialization.hpp    # SensorBinaryCodec ("FVUS" + FNV-1a), SensorJsonCodec
│   ├── sensor_persistence.hpp      # SensorRegistryFileStore (atomic tmp + rename)
│   ├── sensor_manager.hpp          # UniversalSensorManager orchestrator
│   └── sensors.hpp                 # Umbrella header
└── src/
    ├── sensor_types.cpp
    ├── sensor_device.cpp
    ├── sensor_validation.cpp
    ├── sensor_factory.cpp
    ├── sensor_registry.cpp
    ├── sensor_event_publisher.cpp
    ├── sensor_configuration.cpp
    ├── sensor_serialization.cpp
    ├── sensor_persistence.cpp
    └── sensor_manager.cpp
```

---

## 2. Supported Sensor Families (25 Types)

| Category | Types | Payload Kind | Safety Critical Default |
|---|---|---|---|
| **HazardDetection** | `Smoke`, `CO`, `Heat`, `Flame`, `Gas` | `Scalar` / `BinaryState` | Yes |
| **Environmental** | `Temperature`, `CO2`, `Pressure`, `Humidity` | `Scalar` | `Temperature`, `Pressure` |
| **VisionAndRadar** | `Radar`, `ThermalCamera`, `RgbCamera` | `RadarTargets` / `ThermalFrame` / `RgbFrame` | `Radar`, `ThermalCamera` |
| **OccupancyAndAccess** | `Motion`, `Occupancy`, `Door`, `Window` | `BinaryState` / `IntegerCount` | `Occupancy`, `Door` |
| **LifeSafetyActuation** | `Water`, `Sprinkler`, `FireAlarm`, `ManualSwitch` | `Scalar` / `BinaryState` | Yes |
| **BuildingInfrastructure** | `Power`, `UPS`, `Elevator`, `HVAC`, `Ventilation` | `Scalar` / `BinaryState` | Yes |

Every `UniversalSensorDescriptor` carries: `id` (`SensorId`), `metadata`, `location` (`Point3D`, yaw/pitch, `BoundingBox`), `building_mapping` (`building_id`, `floor_id`, `zone_id`, `room_id`, `attached_asset_id`), `calibration` (`gain`, `offset`, bounds, TTL/expiry), `status`, `health`, `confidence`, `quality`, timestamps (`created_at`, `updated_at`, `last_sample_at`), `owner`, `statistics`, and lifecycle state rules.

---

## 3. Data Flow & Sequence

```mermaid
flowchart LR
  Spec["SensorCreationSpec"] --> Fac["SensorFactory::create"]
  Fac --> Val["SensorValidator"]
  Val --> Dev["ManagedSensor (RAII)"]
  Dev --> Reg["UniversalSensorRegistry"]
  Sample["SensorSample"] --> Mgr["UniversalSensorManager::ingest_sample"]
  Mgr --> Dev
  Dev -->|"Calibrate + Quality + Stats"| Pub["EventBusSensorPublisher"]
  Pub -->|"BusEvent (Critical/High/Normal)"| Bus["events::EventBus"]
  Reg --> Ser["SensorBinaryCodec / FileStore"]
```

```mermaid
sequenceDiagram
  participant Caller
  participant Mgr as UniversalSensorManager
  participant Reg as UniversalSensorRegistry
  participant Dev as ManagedSensor
  participant Pub as EventBusSensorPublisher
  participant Bus as events::EventBus

  Caller->>Mgr: ingest_sample(sample)
  Mgr->>Reg: find_by_id(sample.sensor_id)
  Reg-->>Mgr: shared_ptr<ISensor>
  Mgr->>Dev: ingest_sample(sample, now)
  Dev-->>Mgr: calibrated SensorSample + updated health/quality
  Mgr->>Pub: on_sample_ingested(descriptor, sample)
  Pub->>Bus: publish_event(BusEvent)
  Mgr-->>Caller: Core::Result<SensorSample>
```

---

## 4. Lifecycle State Machine

```mermaid
stateDiagram-v2
  [*] --> Provisioned
  Provisioned --> Initializing
  Provisioned --> Active
  Provisioned --> Standby
  Provisioned --> Decommissioned
  Initializing --> Active
  Initializing --> Standby
  Initializing --> Maintenance
  Initializing --> Faulted
  Active --> Standby
  Active --> Maintenance
  Active --> Faulted
  Standby --> Active
  Standby --> Maintenance
  Standby --> Faulted
  Maintenance --> Initializing
  Maintenance --> Active
  Maintenance --> Standby
  Faulted --> Initializing
  Faulted --> Maintenance
  Faulted --> Active
  Active --> Decommissioned
  Standby --> Decommissioned
  Maintenance --> Decommissioned
  Faulted --> Decommissioned
  Decommissioned --> [*]
```

`Decommissioned` is strictly terminal (`SensorLifecycle::can_transition`), and sample ingestion fails closed on decommissioned devices.

---

## 5. Thread Safety, Memory & Performance Analysis

- **Ownership & Thread Safety:** `ManagedSensor`, `UniversalSensorRegistry`, `UniversalSensorManager`, and `EventBusSensorPublisher` are explicitly non-copyable (`kIsSingleOwnerNonCopyable` statically asserted). `UniversalSensorRegistry` uses `std::shared_mutex` allowing concurrent multi-reader queries alongside serialized registrations/unregistrations. Each `ManagedSensor` guards internal state and its bounded `std::deque<SensorSample>` ring (`max_history = 64`) under an internal `std::mutex`.
- **Bounded Memory:** Hard bounds enforce `kMaxUniversalSensors = 65536`, bounded per-sensor sample rings, `kMaxCodecStringBytes = 256`, and `kDefaultMaxSensorSnapshotBytes = 32 MiB`, preventing unbounded heap growth under sustained telemetry intake.
- **Deterministic Persistence:** `SensorBinaryCodec` embeds magic `0x46565553` (`"FVUS"`), contract version `1.0.0`, and an FNV-1a integrity checksum; `SensorRegistryFileStore` commits via atomic `<path>.tmp.<seq>` + `std::filesystem::rename`.
