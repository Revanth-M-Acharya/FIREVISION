#include "test_harness.hpp"

#include <iostream>
#include <string>
#include <vector>

#include "firevision/building_state/bsm_persistence.hpp"
#include "firevision/building_state/building_importer.hpp"
#include "firevision/building_state/building_queries.hpp"
#include "firevision/building_state/delta_engine.hpp"
#include "firevision/building_state/world_state_manager.hpp"
#include "firevision/diagnostics/profiler.hpp"
#include "firevision/events/event_bus.hpp"

int main() {
    using namespace firevision;
    using namespace firevision::diagnostics;
    using namespace firevision::building_state;

    const time::DefaultTimeProvider tp;
    PerformanceProfiler profiler(4096U, &tp);
    FV_ASSERT(profiler.is_enabled());

    const std::string fixture_path =
        std::string(FIREVISION_SOURCE_DIR) + "/tests/fixtures/synthetic_building_v1.json";

    // 1. Measure Import Time (plus CPU, Memory, Allocation Count)
    StaticBuildingDigitalModel imported_dm;
    for (int i = 0; i < 5; ++i) {
        ScopedProfile scope(profiler, ProfileCategory::ImportTime, "BuildingImporter::import_json_file");
        const BuildingImporter importer(&tp);
        const auto res = importer.import_json_file(fixture_path);
        FV_ASSERT(res.success && res.digital_model.has_value());
        if (i == 0) {
            imported_dm = res.digital_model.value();
        }
    }
    const auto imp_sum = profiler.summarize(ProfileCategory::ImportTime);
    FV_ASSERT(imp_sum.count == 5U);
    FV_ASSERT(imp_sum.total_allocations > 0U);
    FV_ASSERT(imp_sum.total_allocated_bytes > 0U);
    FV_ASSERT(imp_sum.total_latency.nanoseconds() > 0);

    // 2. Measure Event Dispatch Time
    events::EventBus bus(events::EventBusConfig{1024U, events::BackpressurePolicy::RejectNewest}, &tp);
    std::size_t recv_count = 0U;
    events::FunctionSubscriber sub([&](const events::BusEvent& /*ev*/) { ++recv_count; });
    const auto sub_guard = bus.subscribe_scoped(events::EventFilter{}, sub);
    const events::EventPublisher pub(bus, events::EventSource{"ProfNode", "0", 1U});

    {
        ScopedProfile scope(profiler, ProfileCategory::EventDispatchTime, "EventBus::publish+dispatch_200");
        for (int i = 0; i < 200; ++i) {
            FV_ASSERT(pub.publish(events::SupportedEventKind::SensorUpdated,
                                  events::EventPriority::Normal, "evt").accepted);
        }
        FV_ASSERT(bus.dispatch_pending() == 200U);
    }
    FV_ASSERT(recv_count == 200U);

    // Seed WorldStateManager with occupants + sensors + fire hazard for Snapshot/Delta/Serialization/Query profiling
    WorldStateManager mgr(imported_dm, time::Duration::from_seconds(30), tp, &bus);
    const auto now = tp.steady_clock().now();
    const DynamicObservationMeta meta{
        "prof-src", ProvenanceKind::SyntheticDemo, EpistemicLabel::Known, 0.95, now, now, 1U};

    for (std::uint64_t sid = 1U; sid <= 20U; ++sid) {
        SensorRegistrationRecord s;
        s.id = domain::ids::SensorId(sid);
        s.type = SensorType::TemperatureSensor;
        s.floor_id = domain::ids::FloorId(1U);
        s.zone_id = domain::ids::ZoneId(10U);
        s.position = geometry::Point3D{static_cast<double>(sid % 12U), 4.0, 1.5};
        s.source_id = "sen-" + std::to_string(sid);
        s.provenance = ProvenanceKind::SyntheticDemo;
        s.health = SensorHealthStatus::Online;
        s.calibration = CalibrationMetadata{"v1", now, now, 1.0, 0.0, true};
        s.max_reading_age = time::Duration::from_seconds(10);
        FV_ASSERT(mgr.register_sensor(UpdateEnvelope{"prof-src", sid}, s).ok());
    }
    for (std::uint64_t oid = 1U; oid <= 100U; ++oid) {
        OccupantDynamicState occ{domain::ids::OccupantId(oid), domain::ids::FloorId(1U),
                                 domain::ids::ZoneId(10U),
                                 {static_cast<double>(oid % 10U) + 0.5, 4.0, 0.5}, 1U, false, meta};
        FV_ASSERT(mgr.apply_occupant_update(UpdateEnvelope{"prof-src", 100U + oid}, occ).ok());
    }
    HazardRegion fire;
    fire.id = domain::ids::HazardId(900U);
    fire.floor_id = domain::ids::FloorId(1U);
    fire.zone_id = domain::ids::ZoneId(10U);
    fire.category = HazardCategory::Fire;
    fire.source_kind = EnvironmentSourceKind::Measured;
    fire.footprint = geometry::Polygon{{{2.0, 2.0}, {5.0, 2.0}, {5.0, 6.0}, {2.0, 6.0}}};
    fire.intensity = 0.85;
    fire.meta = meta;
    FV_ASSERT(mgr.update_hazard_region(UpdateEnvelope{"prof-src", 500U}, fire).ok());

    // 3. Measure Snapshot Time
    WorldStateSnapshot snap1;
    WorldStateSnapshot snap2;
    for (int i = 0; i < 5; ++i) {
        ScopedProfile scope(profiler, ProfileCategory::SnapshotTime, "WorldStateManager::snapshot");
        snap1 = mgr.snapshot();
    }
    OccupantDynamicState moved{domain::ids::OccupantId(1U), domain::ids::FloorId(1U),
                               domain::ids::ZoneId(10U), {7.5, 6.5, 0.5}, 1U, false, meta};
    FV_ASSERT(mgr.apply_occupant_update(UpdateEnvelope{"prof-src", 600U}, moved).ok());
    snap2 = mgr.snapshot();

    // 4. Measure Delta Time (diff + apply)
    const DeltaEncoder delta_enc;
    BuildingStateDelta delta;
    {
        ScopedProfile scope(profiler, ProfileCategory::DeltaTime, "DeltaEncoder::compute_delta+apply");
        delta = delta_enc.compute_delta(snap1, snap2);
        const DeltaMerger merger;
        FV_ASSERT(merger.apply(snap1, delta).ok());
    }

    // 5. Measure Serialization Time (Full Checkpoint vs Delta Binary)
    BsmCheckpoint cp;
    cp.static_model = imported_dm;
    cp.world_snapshot = snap2;
    const BsmCheckpointSerializer cp_ser;
    std::vector<std::uint8_t> cp_bytes;
    std::vector<std::uint8_t> delta_bytes;
    {
        ScopedProfile scope(profiler, ProfileCategory::SerializationTime, "BsmCheckpointSerializer::serialize");
        cp_bytes = cp_ser.serialize_bytes(cp);
    }
    {
        ScopedProfile scope(profiler, ProfileCategory::SerializationTime, "DeltaEncoder::serialize");
        delta_bytes = delta_enc.serialize_bytes(delta);
    }
    FV_ASSERT(!cp_bytes.empty() && !delta_bytes.empty());
    FV_ASSERT(delta_bytes.size() < cp_bytes.size());

    // 6. Measure Query Time (Cold + Cached Spatial Queries)
    const BuildingQueryEngine qe(imported_dm, snap2);
    for (int i = 0; i < 10; ++i) {
        ScopedProfile scope(profiler, ProfileCategory::QueryTime, "BuildingQueryEngine::spatial_batch");
        FV_ASSERT(qe.nearest_sensors({4.0, 4.0, 1.5}, 3U).ok());
        FV_ASSERT(qe.rooms_in_radius({5.0, 5.0, 1.0}, units::Distance(5.0)).ok());
        FV_ASSERT(qe.sensors_near_fire(units::Distance(3.0)).ok());
        FV_ASSERT(qe.occupants_inside_zone(domain::ids::ZoneId(10U)).ok());
    }

    // 7. Measure General Latency + Explicit Heap Allocation Counting + Disabled No-Op Mode
    {
        ScopedProfile scope(profiler, ProfileCategory::Latency, "ControlledHeapAlloc_64KB");
        volatile std::uint8_t sink = 0U;
        std::vector<std::uint8_t> buf(65536U, 0x5AU);
        sink = buf[0];
        FV_ASSERT(sink == 0x5AU);
    }
    const std::size_t before_disable = profiler.sample_count();
    profiler.set_enabled(false);
    {
        ScopedProfile disabled_scope(profiler, ProfileCategory::Latency, "ShouldNotRecord");
    }
    FV_ASSERT(profiler.sample_count() == before_disable);
    profiler.set_enabled(true);

    // 8. Generate and validate full ProfileReport (Memory, CPU, Latency, AllocationCount, 6 op categories)
    const ProfileReport rep = profiler.generate_report();
    FV_ASSERT(rep.memory_end.peak_rss_bytes > 0U);
    FV_ASSERT(rep.memory_end.current_rss_bytes > 0U);
    FV_ASSERT(rep.memory_end.total_allocations > 0U);
    FV_ASSERT(rep.memory_end.total_allocated_bytes > 0U);
    FV_ASSERT(rep.cpu_total.total_cpu_time().nanoseconds() >= 0);

    for (const auto& cs : rep.categories) {
        FV_ASSERT(cs.count >= 1U);
    }

    const std::string text_rep = rep.to_text_report();
    FV_ASSERT(text_rep.find("QueryTime") != std::string::npos);
    FV_ASSERT(text_rep.find("SerializationTime") != std::string::npos);
    FV_ASSERT(text_rep.find("ImportTime") != std::string::npos);
    FV_ASSERT(text_rep.find("SnapshotTime") != std::string::npos);
    FV_ASSERT(text_rep.find("DeltaTime") != std::string::npos);
    FV_ASSERT(text_rep.find("EventDispatchTime") != std::string::npos);
    std::cout << text_rep << std::flush;

    return 0;
}
