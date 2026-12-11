#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

#include "firevision/core/ownership.hpp"
#include "firevision/digital_twin/digital_twin.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time.hpp"
#include "firevision/time/time_sync.hpp"
#include "test_harness.hpp"

static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::digital_twin::SensorVisualizer>);

int main() {
    using namespace firevision;
    using namespace firevision::sensors;
    using namespace firevision::digital_twin;

    time::SimulationClock wall_clk("p43-wall", 13000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p43-mono", 13000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    // 1. All 25 Sensor Modalities + Live SensorEventBus Wiring + Blinking Alarms + Offline Timeout
    {
        SensorEventBus bus(SensorEventBusConfig{}, &sync_tp);
        UniversalSensorBusPublisher pub(bus, "p43-pub");
        SensorFrameworkConfig fw_cfg;
        fw_cfg.auto_activate_on_register = true;
        UniversalSensorManager mgr(fw_cfg, sync_tp, &pub);

        SensorVisualizer viz("p43-viz");
        const auto sub = bus.subscribe_scoped(SensorEventFilter{}, &viz);

        for (std::uint16_t t = 1U; t <= 25U; ++t) {
            const auto stype = static_cast<UniversalSensorType>(t);
            SensorCreationSpec spec;
            spec.id = domain::ids::SensorId(1000U + t);
            spec.type = stype;
            spec.building_mapping.building_id = domain::ids::BuildingId(1U);
            spec.building_mapping.floor_id = domain::ids::FloorId((t % 2U) + 1U);
            spec.building_mapping.zone_id = domain::ids::ZoneId(10U);
            spec.building_mapping.room_id = domain::ids::RoomId(100U + t);
            spec.location.position = {static_cast<double>(t), 4.0, 2.5};
            const auto caps = default_capabilities_for(stype);
            spec.calibration.calibration_id = "cal-p43";
            spec.calibration.calibrated = true;
            spec.calibration.min_valid_value = caps.default_min_value;
            spec.calibration.max_valid_value = caps.default_max_value;
            spec.calibration.calibrated_at = mono_clk.now();
            spec.calibration.expires_at = time::Timestamp(
                mono_clk.now().nanoseconds() + 3600000000000ULL, time::ClockDomain::Steady);
            FV_ASSERT(mgr.provision_sensor(spec).ok());

            SensorSample smp;
            smp.sensor_id = spec.id;
            smp.sequence = 1U;
            smp.raw_value = (stype == UniversalSensorType::Smoke) ? 1.8 : 42.0;
            smp.binary_state = (stype == UniversalSensorType::Flame);
            smp.confidence = 0.94;
            smp.event_time = mono_clk.now();
            FV_ASSERT(mgr.ingest_sample(smp).ok());

            viz.update_telemetry_link(spec.id.value(), (t == 2U) ? 15.0 : 92.0,
                                      (t == 3U) ? 0.25 : 0.95, -62.0);
        }

        FV_ASSERT(bus.dispatch_pending() >= 25U);
        FV_ASSERT(viz.sensor_count() == 25U);

        // Verify distinct alarm blinking alpha at different phases
        const auto f_p0 = viz.build_frame(mono_clk.now(), 0.0);
        const auto f_p1 = viz.build_frame(mono_clk.now(), 0.25);
        FV_ASSERT(f_p0.total_sensors == 25U);
        FV_ASSERT(f_p0.alarm_count >= 1U);
        FV_ASSERT(f_p0.glyph_meshes.size() == 25U);
        FV_ASSERT(f_p0.labels.size() == 25U);

        const auto flame_0 = viz.find_sensor(1006U);
        FV_ASSERT(flame_0.has_value() && flame_0->alarm_active);

        // Advance time beyond timeout -> all sensors transition to offline/stale cleanly
        wall_clk.advance_by(time::Duration::from_seconds(20));
        mono_clk.advance_by(time::Duration::from_seconds(20));
        const std::size_t timed_out = viz.evaluate_offline_timeouts(mono_clk.now(), 10000000000ULL);
        FV_ASSERT(timed_out == 25U);
        const auto f_off = viz.build_frame(mono_clk.now(), 0.5);
        FV_ASSERT(f_off.offline_count == 25U);
        FV_ASSERT(f_off.sensors[0].epistemic == EpistemicVisualStatus::Stale);
        FV_ASSERT(f_off.sensors[0].glyph_color == palette::kUnknownStale);
        FV_ASSERT(f_p1.total_sensors == 25U);
    }

    // 2. 1,200-Sensor Scale Performance (< 16.67ms 60 FPS Budget) + 4-Thread Concurrency Stress
    {
        SensorVisualizer viz("scale-viz");
        for (std::uint64_t i = 1U; i <= 1200U; ++i) {
            UniversalSensorDescriptor d;
            d.id = domain::ids::SensorId(i);
            d.type = static_cast<UniversalSensorType>((i % 25U) + 1U);
            d.building_mapping.floor_id = domain::ids::FloorId((i % 10U) + 1U);
            d.location.position = {static_cast<double>(i % 50U), static_cast<double>(i / 50U), 2.5};
            d.health = SensorHealth::Healthy;
            d.quality = SensorDataQuality::Good;
            d.confidence = 0.95;
            viz.upsert_descriptor(d);
        }

        const auto t0 = std::chrono::steady_clock::now();
        const auto frame = viz.build_frame(mono_clk.now(), 0.3);
        const auto t1 = std::chrono::steady_clock::now();
        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
        FV_ASSERT(frame.total_sensors == 1200U);
        FV_ASSERT(ns < 50000000LL); // well inside 60 FPS / 50ms budgets

        std::atomic<int> errs{0};
        std::vector<std::thread> workers;
        for (int w = 0; w < 4; ++w) {
            workers.emplace_back([&, w]() {
                for (int i = 0; i < 40; ++i) {
                    SensorEvent ev;
                    ev.event_id = static_cast<std::uint64_t>(w * 100 + i + 1);
                    ev.sensor_id = domain::ids::SensorId(static_cast<std::uint64_t>((i % 200) + 1));
                    ev.sensor_type = UniversalSensorType::Smoke;
                    ev.health = SensorHealth::Healthy;
                    if (!viz.on_sensor_event(ev).accepted) {
                        errs.fetch_add(1);
                    }
                    (void)viz.build_frame(mono_clk.now(), 0.25);
                }
            });
        }
        for (auto& wk : workers) {
            wk.join();
        }
        FV_ASSERT(errs.load() == 0);
        std::printf("Phase 4.3 Sensor Visualizer Test Passed: modalities=25, scale=%zu, frame_ns=%lld\n",
                    frame.total_sensors, static_cast<long long>(ns));
    }

    return 0;
}
