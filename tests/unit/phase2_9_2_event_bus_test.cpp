#include "test_harness.hpp"

#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include "firevision/building_state/building_state_engine.hpp"
#include "firevision/events/event_bus.hpp"

namespace {

class LegacyRecorder final : public firevision::events::EventListener {
public:
    void on_event(const firevision::events::Event& event) override {
        received.push_back(event);
    }
    std::vector<firevision::events::Event> received{};
};

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::events;

    const time::DefaultTimeProvider tp;

    // 1. SupportedEventKind catalog completeness (all 16 required domain/infra events)
    const std::vector<SupportedEventKind> all_kinds = {
        SupportedEventKind::OccupantMoved,
        SupportedEventKind::FirefighterMoved,
        SupportedEventKind::SensorUpdated,
        SupportedEventKind::SmokeChanged,
        SupportedEventKind::FireChanged,
        SupportedEventKind::HazardChanged,
        SupportedEventKind::EnvironmentChanged,
        SupportedEventKind::MissionRequested,
        SupportedEventKind::MissionCancelled,
        SupportedEventKind::BuildingUpdated,
        SupportedEventKind::CheckpointSaved,
        SupportedEventKind::CheckpointLoaded,
        SupportedEventKind::ConfigurationChanged,
        SupportedEventKind::ServiceStarted,
        SupportedEventKind::ServiceStopped,
        SupportedEventKind::HealthChanged,
    };
    FV_ASSERT(all_kinds.size() == 16U);
    for (const auto kind : all_kinds) {
        const auto parsed = parse_supported_event_kind(event_code(kind));
        FV_ASSERT(parsed.has_value());
        FV_ASSERT(*parsed == kind);
        FV_ASSERT(!std::string(to_string(kind)).empty());
        FV_ASSERT(!std::string(default_topic(kind)).empty());
    }

    // 2. Priority scheduling (Critical > High > Normal > Low) + FIFO within priority
    {
        EventBus bus(EventBusConfig{32U, BackpressurePolicy::RejectNewest}, &tp);
        std::vector<std::string> order;
        FunctionSubscriber sub([&](const BusEvent& ev) { order.push_back(ev.summary); });
        const auto scoped = bus.subscribe_scoped(EventFilter{}, sub);
        FV_ASSERT(scoped.is_active());

        const EventPublisher pub(bus, EventSource{"TestComp", "inst-1", 42U});
        FV_ASSERT(pub.publish(SupportedEventKind::BuildingUpdated, EventPriority::Low, "low-1").accepted);
        FV_ASSERT(pub.publish(SupportedEventKind::SensorUpdated, EventPriority::Normal, "norm-1").accepted);
        FV_ASSERT(pub.publish(SupportedEventKind::HazardChanged, EventPriority::High, "high-1").accepted);
        FV_ASSERT(pub.publish(SupportedEventKind::FireChanged, EventPriority::Critical, "crit-1").accepted);
        FV_ASSERT(pub.publish(SupportedEventKind::FireChanged, EventPriority::Critical, "crit-2").accepted);
        FV_ASSERT(pub.publish(SupportedEventKind::SensorUpdated, EventPriority::Normal, "norm-2").accepted);

        const std::size_t dispatched = bus.dispatch_pending();
        FV_ASSERT(dispatched == 6U);
        FV_ASSERT(order.size() == 6U);
        FV_ASSERT(order[0] == "crit-1");
        FV_ASSERT(order[1] == "crit-2");
        FV_ASSERT(order[2] == "high-1");
        FV_ASSERT(order[3] == "norm-1");
        FV_ASSERT(order[4] == "norm-2");
        FV_ASSERT(order[5] == "low-1");

        const EventBusStatistics stats = bus.statistics();
        FV_ASSERT(stats.published_count == 6U);
        FV_ASSERT(stats.dispatched_count == 6U);
        FV_ASSERT(stats.delivered_count == 6U);
        FV_ASSERT(stats.last_sequence_number == 6U);
        FV_ASSERT(stats.queue_depth == 0U);
        FV_ASSERT(stats.queue_high_watermark == 6U);
    }

    // 3. Topic wildcard filtering, priority threshold, source filtering, RAII unsubscribe
    {
        EventBus bus(EventBusConfig{}, &tp);
        std::vector<std::string> bsm_topics;
        std::vector<std::string> high_only;

        FunctionSubscriber sub_bsm([&](const BusEvent& ev) {
            bsm_topics.push_back(ev.metadata.topic.name);
        });
        FunctionSubscriber sub_high([&](const BusEvent& ev) {
            high_only.push_back(ev.metadata.source.component);
        });

        EventFilter bsm_filter;
        bsm_filter.topic_pattern = "bsm.*";
        const auto s1 = bus.subscribe_scoped(bsm_filter, sub_bsm);

        EventFilter high_filter;
        high_filter.min_priority = EventPriority::High;
        high_filter.source_component = "SensorFusion";
        {
            const auto s2 = bus.subscribe_scoped(high_filter, sub_high);
            const EventPublisher p_sf(bus, EventSource{"SensorFusion", "node-a", 7U});
            const EventPublisher p_cfg(bus, EventSource{"ConfigService", "node-a", 0U});

            (void)p_sf.publish(SupportedEventKind::OccupantMoved, EventPriority::High, "occ", 7U, 99U);
            (void)p_sf.publish(SupportedEventKind::SensorUpdated, EventPriority::Normal, "low");
            (void)p_cfg.publish(SupportedEventKind::ConfigurationChanged, EventPriority::Critical, "cfg");
            (void)bus.dispatch_pending();
        }
        // s2 is out of scope -> unsubscribed cleanly; s1 remains active
        FV_ASSERT(bsm_topics.size() == 2U);
        FV_ASSERT(high_only.size() == 1U);
        FV_ASSERT(high_only[0] == "SensorFusion");
        FV_ASSERT(s1.is_active());
    }

    // 4. Backpressure policies: RejectNewest, DropOldest, DropLowestPriority, BlockUntilSpace
    {
        // RejectNewest
        EventBus q_reject(EventBusConfig{2U, BackpressurePolicy::RejectNewest}, &tp);
        const EventPublisher p1(q_reject, EventSource{"Gen", "1", 0U});
        FV_ASSERT(p1.publish(SupportedEventKind::SmokeChanged, EventPriority::Normal, "a").accepted);
        FV_ASSERT(p1.publish(SupportedEventKind::SmokeChanged, EventPriority::Normal, "b").accepted);
        const PublishResult overflow =
            p1.publish(SupportedEventKind::SmokeChanged, EventPriority::Critical, "c");
        FV_ASSERT(!overflow.accepted);
        FV_ASSERT(q_reject.statistics().rejected_count == 1U);

        // DropOldest
        EventBus q_drop_old(EventBusConfig{2U, BackpressurePolicy::DropOldest}, &tp);
        const EventPublisher p2(q_drop_old, EventSource{"Gen", "1", 0U});
        FV_ASSERT(p2.publish(SupportedEventKind::HealthChanged, EventPriority::Normal, "1").accepted);
        FV_ASSERT(p2.publish(SupportedEventKind::HealthChanged, EventPriority::Normal, "2").accepted);
        const PublishResult evict =
            p2.publish(SupportedEventKind::HealthChanged, EventPriority::Normal, "3");
        FV_ASSERT(evict.accepted);
        FV_ASSERT(evict.dropped_existing);
        FV_ASSERT(q_drop_old.statistics().dropped_backpressure_count == 1U);
        std::vector<std::string> got;
        FunctionSubscriber sub([&](const BusEvent& ev) { got.push_back(ev.summary); });
        const auto sc = q_drop_old.subscribe_scoped(EventFilter{}, sub);
        (void)q_drop_old.dispatch_pending();
        FV_ASSERT(got.size() == 2U && got[0] == "2" && got[1] == "3");

        // DropLowestPriority
        EventBus q_drop_low(EventBusConfig{2U, BackpressurePolicy::DropLowestPriority}, &tp);
        const EventPublisher p3(q_drop_low, EventSource{"Gen", "1", 0U});
        FV_ASSERT(p3.publish(SupportedEventKind::BuildingUpdated, EventPriority::Low, "low").accepted);
        FV_ASSERT(p3.publish(SupportedEventKind::FireChanged, EventPriority::Critical, "crit1").accepted);
        const PublishResult prio_evict =
            p3.publish(SupportedEventKind::FireChanged, EventPriority::Critical, "crit2");
        FV_ASSERT(prio_evict.accepted);
        FV_ASSERT(prio_evict.dropped_existing);
        // Low arriving when full of Critical must be rejected
        FV_ASSERT(!p3.publish(SupportedEventKind::BuildingUpdated, EventPriority::Low, "low2").accepted);

        // BlockUntilSpace: producer unblocks once consumer drains capacity
        EventBus q_block(
            EventBusConfig{1U, BackpressurePolicy::BlockUntilSpace, std::chrono::milliseconds(500)},
            &tp);
        const EventPublisher p4(q_block, EventSource{"Gen", "1", 0U});
        FV_ASSERT(p4.publish(SupportedEventKind::ServiceStarted, EventPriority::Normal, "first").accepted);
        std::atomic<bool> second_done{false};
        std::thread waiter([&]() {
            const PublishResult blk =
                p4.publish(SupportedEventKind::ServiceStopped, EventPriority::Normal, "second");
            FV_ASSERT(blk.accepted);
            second_done.store(true, std::memory_order_release);
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        FV_ASSERT(!second_done.load(std::memory_order_acquire));
        FV_ASSERT(q_block.dispatch_pending() == 1U);
        waiter.join();
        FV_ASSERT(second_done.load(std::memory_order_acquire));
        FV_ASSERT(q_block.dispatch_pending() == 1U);
    }

    // 5. Thread-safe concurrent publishers + async dispatcher + re-entrancy
    {
        EventBus async_bus(
            EventBusConfig{8192U, BackpressurePolicy::BlockUntilSpace,
                           std::chrono::milliseconds(50), 256U},
            &tp);
        std::atomic<std::size_t> received{0U};
        FunctionSubscriber sub([&](const BusEvent& ev) {
            FV_ASSERT(ev.metadata.sequence_number > 0U);
            FV_ASSERT(ev.metadata.timestamp.nanoseconds() > 0U);
            received.fetch_add(1U, std::memory_order_relaxed);
        });
        const auto sc = async_bus.subscribe_scoped(EventFilter{}, sub);
        async_bus.start_async_dispatcher();
        FV_ASSERT(async_bus.is_async_running());

        constexpr int kThreads = 4;
        constexpr int kPerThread = 250;
        std::vector<std::thread> producers;
        for (int t = 0; t < kThreads; ++t) {
            producers.emplace_back([&, t]() {
                const EventPublisher pub(async_bus, EventSource{"Worker", std::to_string(t), 0U});
                for (int i = 0; i < kPerThread; ++i) {
                    const PublishResult res =
                        pub.publish(SupportedEventKind::SensorUpdated, EventPriority::Normal);
                    FV_ASSERT(res.accepted);
                }
            });
        }
        for (auto& th : producers) {
            th.join();
        }

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (received.load(std::memory_order_relaxed) <
                   static_cast<std::size_t>(kThreads * kPerThread) &&
               std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        async_bus.stop_async_dispatcher();
        FV_ASSERT(!async_bus.is_async_running());
        FV_ASSERT(received.load() == static_cast<std::size_t>(kThreads * kPerThread));
        FV_ASSERT(async_bus.statistics().rejected_count == 0U);
    }

    // 6. Legacy WorldStateManager + BuildingImporter integration via EventDispatcher interface
    {
        EventBus bus(EventBusConfig{}, &tp);
        LegacyRecorder legacy_rec;
        const std::uint64_t leg_id = bus.subscribe(EventType{0U, ""}, legacy_rec);

        std::size_t bus_sub_count = 0U;
        FunctionSubscriber bus_sub([&](const BusEvent& ev) {
            FV_ASSERT(!ev.metadata.source.component.empty());
            ++bus_sub_count;
        });
        const auto bus_sc = bus.subscribe_scoped(EventFilter{}, bus_sub);

        const std::string fixture_path =
            std::string(FIREVISION_SOURCE_DIR) + "/tests/fixtures/synthetic_building_v1.json";
        const building_state::BuildingImporter importer(&tp);
        const auto mgr_res = importer.import_into_world_manager(
            fixture_path, time::Duration::from_seconds(10), tp, &bus);
        FV_ASSERT(mgr_res.ok());

        building_state::OccupantDynamicState occ;
        occ.occupant_id = domain::ids::OccupantId(700U);
        occ.floor_id = domain::ids::FloorId(1U);
        occ.zone_id = domain::ids::ZoneId(10U);
        occ.position = geometry::Point3D{3.0, 4.0, 0.0};
        occ.meta.source_id = "sensor-1";
        occ.meta.provenance = building_state::ProvenanceKind::SyntheticDemo;
        occ.meta.epistemic = building_state::EpistemicLabel::Known;
        occ.meta.confidence = 0.9;
        occ.meta.event_time = tp.steady_clock().now();
        occ.meta.receive_time = occ.meta.event_time;
        occ.meta.evidence_id = 1U;
        FV_ASSERT(mgr_res.value()->apply_occupant_update({"sensor-1", 1U}, occ).ok());

        FV_ASSERT(bus.dispatch_pending() == 1U);
        FV_ASSERT(legacy_rec.received.size() == 1U);
        FV_ASSERT(bus_sub_count == 1U);
        FV_ASSERT(legacy_rec.received.front().source_component == "WorldStateManager");

        bus.unsubscribe(leg_id);
    }

    return 0;
}
