# Phase 2.9.8 — Stress Testing Architecture & Scale Envelope

## Capacity Hardening

To support large production facilities and sustained simulation telemetry without artificial ceiling failures, the following bounded compile-time ceilings were calibrated in `qnx/building-state`:

- `kMaxRoomsPerCollection`: `4096U` → `16384U` ([room_model.hpp](../../qnx/building-state/include/firevision/building_state/room_model.hpp))
- `kMaxInfraItemsPerFamily`: `4096U` → `16384U` ([infrastructure_model.hpp](../../qnx/building-state/include/firevision/building_state/infrastructure_model.hpp))
- `kMaxDynamicEntities`: `4096U` → `131072U` ([dynamic_building_state.hpp](../../qnx/building-state/include/firevision/building_state/dynamic_building_state.hpp))
- `kMaxRegisteredSensors`: `2048U` → `32768U` ([sensor_layer.hpp](../../qnx/building-state/include/firevision/building_state/sensor_layer.hpp))
- `kMaxCheckpointSensors`: `2048U` → `32768U` ([bsm_persistence.hpp](../../qnx/building-state/include/firevision/building_state/bsm_persistence.hpp))
- `DeltaDecoder::read_ops`: aligned upper bound to `kMaxDynamicEntities` ([delta_engine.cpp](../../qnx/building-state/src/delta_engine.cpp))

## Stress Test Workloads (`phase2_9_8_stress_test`)

Implemented in [phase2_9_8_stress_test.cpp](../../tests/unit/phase2_9_8_stress_test.cpp):

1. **Mega-Building Static & Dynamic Scale**:
   - `100` floors, `5,000` rooms (`50` per floor), `100` fire compartment zones, `10,000` sensors, `50,000` occupants, `100` firefighters, and active fire hazard regions.
   - Executes accelerated spatial queries (`nearest_sensors`, `nearest_occupants`, `rooms_in_radius`, `sensors_near_fire`, `occupants_inside_zone`) across the full dataset.
2. **2,000,000 Events Throughput & Backpressure**:
   - 4 concurrent producer threads pumping `500,000` events each (`2,000,000` total) through `EventBus` (`queue_capacity = 32768U`, `BackpressurePolicy::BlockUntilSpace`, async worker thread) with `0` rejected or lost events.
3. **Continuous Concurrent Randomized Simulation**:
   - 4 writer threads performing `2,000` randomized occupant position/floor updates paired with `SimulationClock` + `SynchronizedTimeProvider`, running concurrently with 2 reader threads capturing full `WorldStateSnapshot`s and computing `BuildingStateDelta` diffs.
4. **Leak Verification**:
   - Executes repeated construct → populate → spatial-query → dispatch → teardown cycles and verifies `MemorySample::live_allocations` balance before/after cleanup.
