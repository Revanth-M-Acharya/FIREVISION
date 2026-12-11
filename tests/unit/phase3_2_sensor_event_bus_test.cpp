#include "test_harness.hpp"
#include "test_fixture_locator.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "firevision/building_state/bsm_sensor_sink.hpp"
#include "firevision/building_state/building_importer.hpp"
#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/core/ownership.hpp"
#include "firevision/diagnostics/profiler.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time_sync.hpp"

static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::SensorEventBus>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::UniversalSensorBusPublisher>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::building_state::BsmDigitalTwinSensorSink>);

int main() {
    using namespace firevision;
    using namespace firevision::sensors;
    using namespace firevision::building_state;

    time::SimulationClock wall_clk("p32-wall", 1000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("p32-mono", 1000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    // 1. Priority Queue + Timestamp Ordering within Priority
    {
        SensorEventBus bus(SensorEventBusConfig{}, &sync_tp);
        std::vector<std::pair<events::EventPriority, std::uint64_t>> received;
        const auto sub = bus.subscribe_fn(
            "order-check", SensorEventFilter{},
            [&](const SensorEvent& ev) -> DeliveryAck {
                received.emplace_back(ev.priority, ev.event_time.nanoseconds());
                return DeliveryAck{ev.event_id, "order-check", true, {}};
            });

        auto make_ev = [&](events::EventPriority prio, std::uint64_t ts_ns,
                           UniversalSensorType t) {
            SensorEvent e;
            e.priority = prio;
            e.event_time = time::Timestamp(ts_ns, time::ClockDomain::Steady);
            e.publish_time = e.event_time;
            e.sensor_id = domain::ids::SensorId(1U);
            e.sensor_type = t;
            e.kind = SensorEventKind::SampleReceived;
            e.topic = make_sensor_topic(t, e.kind);
            return e;
        };

        FV_ASSERT(bus.publish(make_ev(events::EventPriority::Normal, 300ULL, UniversalSensorType::CO2)).accepted);
        FV_ASSERT(bus.publish(make_ev(events::EventPriority::Normal, 100ULL, UniversalSensorType::CO2)).accepted);
        FV_ASSERT(bus.publish(make_ev(events::EventPriority::Critical, 500ULL, UniversalSensorType::Flame)).accepted);
        FV_ASSERT(bus.publish(make_ev(events::EventPriority::High, 400ULL, UniversalSensorType::Smoke)).accepted);
        FV_ASSERT(bus.publish(make_ev(events::EventPriority::Normal, 200ULL, UniversalSensorType::CO2)).accepted);

        FV_ASSERT(bus.dispatch_pending() == 5U);
        FV_ASSERT(received.size() == 5U);
        // Expected order: Critical(500) -> High(400) -> Normal(100) -> Normal(200) -> Normal(300)
        FV_ASSERT(received[0].first == events::EventPriority::Critical && received[0].second == 500ULL);
        FV_ASSERT(received[1].first == events::EventPriority::High && received[1].second == 400ULL);
        FV_ASSERT(received[2].second == 100ULL);
        FV_ASSERT(received[3].second == 200ULL);
        FV_ASSERT(received[4].second == 300ULL);
    }

    // 2. Filtering (topic wildcard + floor/zone + RAII ScopedSensorSubscription)
    {
        SensorEventBus bus(SensorEventBusConfig{}, &sync_tp);
        std::size_t hazard_hits = 0U;
        std::size_t zone_hits = 0U;

        const auto h_sub = bus.subscribe_fn(
            "hazard-only", SensorEventFilter{"sensors.hazarddetection.*", events::EventPriority::High},
            [&](const SensorEvent& ev) -> DeliveryAck {
                ++hazard_hits;
                return DeliveryAck{ev.event_id, "hazard-only", true, {}};
            });
        {
            SensorEventFilter zf;
            zf.zone_id = domain::ids::ZoneId(10U);
            const auto z_sub = bus.subscribe_fn(
                "zone-10", zf,
                [&](const SensorEvent& ev) -> DeliveryAck {
                    ++zone_hits;
                    return DeliveryAck{ev.event_id, "zone-10", true, {}};
                });

            SensorEvent e1;
            e1.sensor_id = domain::ids::SensorId(10U);
            e1.sensor_type = UniversalSensorType::Smoke;
            e1.priority = events::EventPriority::High;
            e1.building_mapping.zone_id = domain::ids::ZoneId(10U);
            FV_ASSERT(bus.publish(e1).accepted);

            SensorEvent e2;
            e2.sensor_id = domain::ids::SensorId(11U);
            e2.sensor_type = UniversalSensorType::Humidity;
            e2.priority = events::EventPriority::Normal;
            e2.building_mapping.zone_id = domain::ids::ZoneId(99U);
            FV_ASSERT(bus.publish(e2).accepted);

            FV_ASSERT(bus.dispatch_pending() == 2U);
            FV_ASSERT(hazard_hits == 1U);
            FV_ASSERT(zone_hits == 1U);
        }
        FV_ASSERT(bus.metrics().active_subscriptions == 1U);
    }

    // 3. Backpressure policies (RejectNewest & DropLowestPriority)
    {
        SensorEventBusConfig reject_cfg;
        reject_cfg.queue_capacity = 2U;
        reject_cfg.backpressure_policy = events::BackpressurePolicy::RejectNewest;
        SensorEventBus rbus(reject_cfg, &sync_tp);
        SensorEvent ev;
        ev.sensor_id = domain::ids::SensorId(1U);
        ev.sensor_type = UniversalSensorType::Smoke;
        FV_ASSERT(rbus.publish(ev).accepted);
        FV_ASSERT(rbus.publish(ev).accepted);
        FV_ASSERT(!rbus.publish(ev).accepted);
        FV_ASSERT(rbus.metrics().rejected_backpressure == 1U);

        SensorEventBusConfig drop_cfg;
        drop_cfg.queue_capacity = 2U;
        drop_cfg.backpressure_policy = events::BackpressurePolicy::DropLowestPriority;
        SensorEventBus dbus(drop_cfg, &sync_tp);
        SensorEvent low_ev = ev;
        low_ev.priority = events::EventPriority::Low;
        low_ev.summary = "low";
        SensorEvent crit_ev = ev;
        crit_ev.priority = events::EventPriority::Critical;
        crit_ev.summary = "crit";
        FV_ASSERT(dbus.publish(low_ev).accepted);
        FV_ASSERT(dbus.publish(low_ev).accepted);
        const auto cr_res = dbus.publish(crit_ev);
        FV_ASSERT(cr_res.accepted && cr_res.dropped_existing);
        FV_ASSERT(dbus.metrics().dropped_backpressure == 1U);
    }

    // 4. Acknowledgements, Retries & Dead-Letter Queue
    {
        SensorEventBusConfig ack_cfg;
        ack_cfg.max_retries = 2U;
        SensorEventBus ack_bus(ack_cfg, &sync_tp);
        std::size_t attempts = 0U;
        const auto failing_sub = ack_bus.subscribe_fn(
            "flaky-consumer", SensorEventFilter{},
            [&](const SensorEvent& ev) -> DeliveryAck {
                ++attempts;
                return DeliveryAck{ev.event_id, "flaky-consumer", false, "simulated downstream busy"};
            });

        SensorEvent reliable_ev;
        reliable_ev.sensor_id = domain::ids::SensorId(42U);
        reliable_ev.sensor_type = UniversalSensorType::FireAlarm;
        reliable_ev.priority = events::EventPriority::Critical;
        reliable_ev.requires_ack = true;
        FV_ASSERT(ack_bus.publish(reliable_ev).accepted);

        // Initial delivery + 2 retries = 3 total attempts, then moved to Dead-Letter Queue
        FV_ASSERT(ack_bus.dispatch_pending() == 3U);
        FV_ASSERT(attempts == 3U);
        const auto m = ack_bus.metrics();
        FV_ASSERT(m.nacked == 3U);
        FV_ASSERT(m.retried == 2U);
        FV_ASSERT(m.dead_lettered == 1U);
        FV_ASSERT(ack_bus.dead_letter_events().size() == 1U);
        ack_bus.clear_dead_letters();
        FV_ASSERT(ack_bus.dead_letter_events().empty());
    }

    // 5. SensorEventCodec serialization + corruption rejection
    {
        SensorEvent orig;
        orig.event_id = 77U;
        orig.sequence = 12U;
        orig.kind = SensorEventKind::ThresholdAlert;
        orig.topic = make_sensor_topic(UniversalSensorType::CO, orig.kind);
        orig.priority = events::EventPriority::Critical;
        orig.sensor_id = domain::ids::SensorId(501U);
        orig.sensor_type = UniversalSensorType::CO;
        orig.building_mapping.building_id = domain::ids::BuildingId(901U);
        orig.building_mapping.floor_id = domain::ids::FloorId(1U);
        orig.building_mapping.zone_id = domain::ids::ZoneId(10U);
        orig.building_mapping.room_id = domain::ids::RoomId(101U);
        orig.event_time = mono_clk.now();
        orig.publish_time = mono_clk.now();
        orig.requires_ack = true;
        orig.summary = "CO spike";
        SensorSample smp;
        smp.sensor_id = orig.sensor_id;
        smp.type = UniversalSensorType::CO;
        smp.sequence = 12U;
        smp.raw_value = 180.0;
        smp.calibrated_value = 180.0;
        smp.confidence = 0.94;
        smp.quality = SensorDataQuality::Good;
        smp.event_time = orig.event_time;
        smp.receive_time = orig.event_time;
        orig.sample = smp;

        const auto bytes = SensorEventCodec::serialize(orig);
        const auto back = SensorEventCodec::deserialize(bytes);
        FV_ASSERT(back.ok());
        FV_ASSERT(back.value() == orig);

        auto corrupted = bytes;
        corrupted[corrupted.size() / 2U] ^= 0x11U;
        FV_ASSERT(!SensorEventCodec::deserialize(corrupted).ok());
    }

    // 6. Full Pipeline: Sensor -> Event -> IPC -> Subscribers -> Digital Twin + Replay
    {
        const std::string fixture_path = tests::locate_fixture("synthetic_building_v1.json");
        const BuildingImporter importer(&sync_tp);
        const auto mgr_res = importer.import_into_world_manager(
            fixture_path, time::Duration::from_seconds(60), sync_tp, nullptr);
        FV_ASSERT(mgr_res.ok());
        auto& world_mgr = *mgr_res.value();

        InMemorySensorIpcTransport ipc_transport;

        // Producer Bus (edge/sensor acquisition side)
        SensorEventBus edge_bus(SensorEventBusConfig{}, &sync_tp);
        edge_bus.set_ipc_transport(&ipc_transport);
        FV_ASSERT(edge_bus.add_route(
                      SensorRouteRule{"route-to-twin", SensorEventFilter{}, "qnx/twin/sensors", true})
                      .ok());
        UniversalSensorBusPublisher edge_pub(edge_bus, "edge-node-01");

        SensorFrameworkConfig fw_cfg;
        fw_cfg.auto_activate_on_register = true;
        UniversalSensorManager sensor_mgr(fw_cfg, sync_tp, &edge_pub);

        // Twin Bus (receiving over IPC -> AI subscribers & WorldStateManager Digital Twin)
        SensorEventBus twin_bus(SensorEventBusConfig{}, &sync_tp);
        twin_bus.set_ipc_transport(&ipc_transport);
        BsmDigitalTwinSensorSink twin_sink(world_mgr, "bsm-twin");
        const auto twin_sub = twin_bus.attach_digital_twin(&twin_sink);

        std::size_t ai_subscriber_events = 0U;
        const auto ai_sub = twin_bus.subscribe_fn(
            "ai-fusion-listener", SensorEventFilter{},
            [&](const SensorEvent& ev) -> DeliveryAck {
                ++ai_subscriber_events;
                return DeliveryAck{ev.event_id, "ai-fusion-listener", true, {}};
            });

        // Provision Smoke + Temperature sensors mapped to Floor 1, Zone 10, Room 101
        SensorCreationSpec smoke_spec;
        smoke_spec.id = domain::ids::SensorId(7001U);
        smoke_spec.type = UniversalSensorType::Smoke;
        smoke_spec.building_mapping.building_id = domain::ids::BuildingId(901U);
        smoke_spec.building_mapping.floor_id = domain::ids::FloorId(1U);
        smoke_spec.building_mapping.zone_id = domain::ids::ZoneId(10U);
        smoke_spec.building_mapping.room_id = domain::ids::RoomId(101U);
        smoke_spec.location.position = {4.0, 5.0, 3.0};
        FV_ASSERT(sensor_mgr.provision_sensor(smoke_spec).ok());

        SensorCreationSpec temp_spec = smoke_spec;
        temp_spec.id = domain::ids::SensorId(7002U);
        temp_spec.type = UniversalSensorType::Temperature;
        FV_ASSERT(sensor_mgr.provision_sensor(temp_spec).ok());

        wall_clk.advance_by(time::Duration::from_milliseconds(20));
        mono_clk.advance_by(time::Duration::from_milliseconds(20));

        SensorSample smoke_smp;
        smoke_smp.sensor_id = domain::ids::SensorId(7001U);
        smoke_smp.sequence = 1U;
        smoke_smp.raw_value = 2.4;
        smoke_smp.confidence = 0.95;
        smoke_smp.event_time = mono_clk.now();
        FV_ASSERT(sensor_mgr.ingest_sample(smoke_smp).ok());

        SensorSample temp_smp;
        temp_smp.sensor_id = domain::ids::SensorId(7002U);
        temp_smp.sequence = 1U;
        temp_smp.raw_value = 415.0; // K
        temp_smp.confidence = 0.97;
        temp_smp.event_time = mono_clk.now();
        FV_ASSERT(sensor_mgr.ingest_sample(temp_smp).ok());

        // Pump binary frames across IPC -> Twin Bus -> Subscribers & WorldStateManager
        FV_ASSERT(edge_bus.metrics().ipc_forwarded == 4U);
        FV_ASSERT(twin_bus.pump_ipc() == 4U);
        FV_ASSERT(twin_bus.dispatch_pending() == 4U);

        FV_ASSERT(ai_subscriber_events == 4U);
        FV_ASSERT(twin_sink.applied_count() == 4U);
        FV_ASSERT(twin_sink.failed_count() == 0U);
        FV_ASSERT(world_mgr.snapshot().sensors.size() == 2U);
        FV_ASSERT(world_mgr.bsm_version() >= 4U);

        // Replay historical events to a late-joining subscriber filtered for Smoke only
        std::size_t replayed_smoke = 0U;
        class SmokeReplayCollector final : public ISensorBusSubscriber {
        public:
            explicit SmokeReplayCollector(std::size_t& c) : count(c) {}
            std::string subscriber_name() const override { return "replay-collector"; }
            DeliveryAck on_sensor_event(const SensorEvent& ev) override {
                ++count;
                return DeliveryAck{ev.event_id, "replay-collector", true, {}};
            }
            std::size_t& count;
        } replay_collector(replayed_smoke);

        SensorReplayQuery rq;
        rq.filter.sensor_type = UniversalSensorType::Smoke;
        FV_ASSERT(twin_bus.replay(rq, &replay_collector) == 2U);
        FV_ASSERT(replayed_smoke == 2U);
    }

    // 7. Async Multithreaded Stress & Latency Telemetry
    {
        SensorEventBus async_bus(
            SensorEventBusConfig{16384U, events::BackpressurePolicy::BlockUntilSpace,
                                 std::chrono::milliseconds(200), true, 1U, 2048U, 256U, 1024U},
            &sync_tp);
        std::atomic<std::uint64_t> delivered{0U};
        const auto sub = async_bus.subscribe_fn(
            "async-counter", SensorEventFilter{},
            [&](const SensorEvent& ev) -> DeliveryAck {
                delivered.fetch_add(1U, std::memory_order_relaxed);
                return DeliveryAck{ev.event_id, "async-counter", true, {}};
            });

        async_bus.start_async();
        constexpr int kThreads = 4;
        constexpr std::uint64_t kPerThread = 2500ULL;
        diagnostics::PerformanceProfiler profiler(512U, &sync_tp);
        {
            diagnostics::ScopedProfile prof(profiler, diagnostics::ProfileCategory::EventDispatchTime,
                                            "Phase3.2_SensorEventBus_10k");
            std::vector<std::thread> producers;
            for (int t = 0; t < kThreads; ++t) {
                producers.emplace_back([&, t]() {
                    for (std::uint64_t i = 1U; i <= kPerThread; ++i) {
                        SensorEvent e;
                        e.sensor_id = domain::ids::SensorId(
                            8000U + static_cast<std::uint64_t>(t));
                        e.sensor_type = UniversalSensorType::Temperature;
                        e.sequence = i;
                        e.priority = (i % 10U == 0U) ? events::EventPriority::High
                                                     : events::EventPriority::Normal;
                        e.event_time = mono_clk.now();
                        FV_ASSERT(async_bus.publish(std::move(e)).accepted);
                    }
                });
            }
            for (auto& th : producers) {
                th.join();
            }

            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
            while (delivered.load(std::memory_order_relaxed) <
                       static_cast<std::uint64_t>(kThreads) * kPerThread &&
                   std::chrono::steady_clock::now() < deadline) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        }
        async_bus.stop_async();
        FV_ASSERT(delivered.load() == static_cast<std::uint64_t>(kThreads) * kPerThread);
        const auto m = async_bus.metrics();
        FV_ASSERT(m.rejected_backpressure == 0U);
        std::cout << "Phase 3.2 Sensor Event Bus Test Passed: async_delivered=" << delivered.load()
                  << ", avg_dispatch_latency_ns=" << m.average_latency_ns()
                  << ", total_ns="
                  << profiler.summarize(diagnostics::ProfileCategory::EventDispatchTime)
                         .total_latency.nanoseconds()
                  << '\n';
    }

    return 0;
}
