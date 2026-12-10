#include "test_harness.hpp"
#include "test_fixture_locator.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "firevision/building_state/building_importer.hpp"
#include "firevision/core/ownership.hpp"
#include "firevision/diagnostics/profiler.hpp"
#include "firevision/events/event_bus.hpp"
#include "firevision/sensors/sensors.hpp"
#include "firevision/time/time_sync.hpp"

static_assert(firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::ManagedSensor>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::UniversalSensorRegistry>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::UniversalSensorManager>);
static_assert(
    firevision::core::kIsSingleOwnerNonCopyable<firevision::sensors::EventBusSensorPublisher>);

namespace {

firevision::sensors::SensorCreationSpec make_spec(
    std::uint64_t id,
    firevision::sensors::UniversalSensorType type,
    std::uint64_t building_id = 901U,
    std::uint64_t floor_id = 1U,
    std::uint64_t zone_id = 10U,
    std::uint64_t room_id = 101U,
    firevision::geometry::Point3D pos = {4.0, 5.0, 3.0}) {
    using namespace firevision;
    sensors::SensorCreationSpec spec;
    spec.id = domain::ids::SensorId(id);
    spec.type = type;
    spec.metadata.model = "FV-Industrial-M1";
    spec.metadata.manufacturer = "FireVision-QNX";
    spec.metadata.serial_number = "SN-" + std::to_string(id);
    spec.metadata.firmware_version = "3.1.0";
    spec.metadata.hardware_revision = "rev-B";
    spec.metadata.sampling_period_ms = 500U;
    spec.metadata.tags = {"qnx", "phase3_1"};
    spec.location.position = pos;
    spec.location.orientation_yaw_deg = 45.0;
    spec.location.orientation_pitch_deg = -15.0;
    spec.location.coverage_volume =
        geometry::BoundingBox{{pos.x - 5.0, pos.y - 5.0, pos.z - 2.0},
                              {pos.x + 5.0, pos.y + 5.0, pos.z + 2.0}};
    spec.building_mapping.building_id = domain::ids::BuildingId(building_id);
    spec.building_mapping.floor_id = domain::ids::FloorId(floor_id);
    spec.building_mapping.zone_id = domain::ids::ZoneId(zone_id);
    spec.building_mapping.room_id = domain::ids::RoomId(room_id);
    spec.building_mapping.mount_surface = "ceiling";
    spec.owner.service_instance = "sensor-unit-test";
    spec.owner.operator_group = "fire-command";
    return spec;
}

class CustomTaggedSensor final : public firevision::sensors::ISensor {
public:
    explicit CustomTaggedSensor(firevision::sensors::UniversalSensorDescriptor d)
        : inner_(std::move(d)) {}

    [[nodiscard]] firevision::domain::ids::SensorId id() const noexcept override {
        return inner_.id();
    }
    [[nodiscard]] firevision::sensors::UniversalSensorType type() const noexcept override {
        return inner_.type();
    }
    [[nodiscard]] firevision::sensors::UniversalSensorDescriptor descriptor() const override {
        return inner_.descriptor();
    }
    [[nodiscard]] std::optional<firevision::sensors::SensorSample> latest_sample() const override {
        return inner_.latest_sample();
    }
    [[nodiscard]] std::vector<firevision::sensors::SensorSample> recent_samples() const override {
        return inner_.recent_samples();
    }
    [[nodiscard]] firevision::sensors::SensorOperationalStatus status() const noexcept override {
        return inner_.status();
    }
    [[nodiscard]] firevision::sensors::SensorHealth health() const noexcept override {
        return inner_.health();
    }
    [[nodiscard]] double confidence() const noexcept override { return inner_.confidence(); }
    [[nodiscard]] firevision::sensors::SensorDataQuality quality() const noexcept override {
        return inner_.quality();
    }
    [[nodiscard]] firevision::sensors::SensorRuntimeStatistics statistics() const noexcept override {
        return inner_.statistics();
    }
    [[nodiscard]] firevision::core::Status transition_to(
        firevision::sensors::SensorOperationalStatus target,
        const firevision::time::Timestamp& now) override {
        return inner_.transition_to(target, now);
    }
    [[nodiscard]] firevision::core::Status update_health(
        firevision::sensors::SensorHealth new_health,
        const firevision::time::Timestamp& now) override {
        return inner_.update_health(new_health, now);
    }
    [[nodiscard]] firevision::core::Status apply_calibration(
        const firevision::sensors::SensorCalibration& calibration,
        const firevision::time::Timestamp& now) override {
        return inner_.apply_calibration(calibration, now);
    }
    [[nodiscard]] firevision::core::Result<firevision::sensors::SensorSample> ingest_sample(
        firevision::sensors::SensorSample sample,
        const firevision::time::Timestamp& now) override {
        return inner_.ingest_sample(std::move(sample), now);
    }
    [[nodiscard]] firevision::sensors::SensorHealth evaluate_watchdog(
        const firevision::time::Timestamp& now) override {
        return inner_.evaluate_watchdog(now);
    }
    void record_event_published() noexcept override { inner_.record_event_published(); }

private:
    firevision::sensors::ManagedSensor inner_;
};

} // namespace

int main() {
    using namespace firevision;
    using namespace firevision::sensors;

    time::SimulationClock wall_clk("sensor-wall", 1000000000ULL, time::ClockDomain::System);
    time::SimulationClock mono_clk("sensor-mono", 1000000000ULL, time::ClockDomain::Steady);
    time::SynchronizedTimeProvider sync_tp(wall_clk, mono_clk);

    // 1. Verify ALL 25 supported sensor types + string conversions + capabilities.
    const auto& types = all_supported_sensor_types();
    FV_ASSERT(types.size() == kSupportedSensorTypeCount);
    FV_ASSERT(types.size() == 25U);

    events::EventBus bus(events::EventBusConfig{4096U, events::BackpressurePolicy::RejectNewest},
                         &sync_tp);
    std::atomic<std::uint64_t> bus_events{0U};
    std::atomic<std::uint64_t> high_or_crit_events{0U};
    events::FunctionSubscriber bus_sub([&](const events::BusEvent& ev) {
        bus_events.fetch_add(1U, std::memory_order_relaxed);
        if (ev.metadata.priority == events::EventPriority::High ||
            ev.metadata.priority == events::EventPriority::Critical) {
            high_or_crit_events.fetch_add(1U, std::memory_order_relaxed);
        }
    });
    const auto sub_scope = bus.subscribe_scoped(events::EventFilter{}, bus_sub);
    EventBusSensorPublisher publisher(bus, "phase3_1-test");

    // 2. Configuration loading & validation.
    config::ConfigStore cfg_store;
    cfg_store.set("sensor_max_count", "10000");
    cfg_store.set("sensor_history_capacity", "32");
    cfg_store.set("sensor_max_reading_age_ms", "4000");
    cfg_store.set("sensor_calibration_ttl_ms", "60000");
    cfg_store.set("sensor_publish_events", "true");
    cfg_store.set("sensor_auto_activate", "true");
    cfg_store.set("sensor_owner_component", "UniversalSensorTest");
    cfg_store.set("sensor_owner_instance", "inst-01");
    const auto cfg_res = SensorConfigLoader::from_config_store(cfg_store);
    FV_ASSERT(cfg_res.ok());
    const SensorFrameworkConfig fw_cfg = cfg_res.value();

    {
        config::ConfigStore bad_cfg = cfg_store;
        bad_cfg.set("sensor_max_count", "0");
        FV_ASSERT(!SensorConfigLoader::from_config_store(bad_cfg).ok());
    }

    UniversalSensorManager mgr(fw_cfg, sync_tp, &publisher);

    // 3. Provision all 25 sensor types and verify every required field & building integration.
    const std::string fixture_path = tests::locate_fixture("synthetic_building_v1.json");
    const building_state::BuildingImporter importer(&sync_tp);
    const auto imp_res = importer.import_json_file(fixture_path);
    FV_ASSERT(imp_res.success && imp_res.digital_model.has_value());
    const auto building_id = imp_res.digital_model->model().identity.id.value();

    for (std::size_t i = 0U; i < types.size(); ++i) {
        const UniversalSensorType t = types[i];
        FV_ASSERT(sensor_type_from_string(to_string(t)) == t);

        const auto spec = make_spec(
            1000U + i, t, building_id, (i % 2U) + 1U, 10U, (i % 2U == 0U ? 101U : 102U),
            {static_cast<double>(i) * 1.5, 5.0, (i % 2U == 0U ? 3.0 : 7.0)});
        const auto prov = mgr.provision_sensor(spec);
        FV_ASSERT(prov.ok());

        const UniversalSensorDescriptor desc = prov.value()->descriptor();
        FV_ASSERT(desc.id.value() == 1000U + i);
        FV_ASSERT(desc.type == t);
        FV_ASSERT(desc.status == SensorOperationalStatus::Active);
        FV_ASSERT(desc.health == SensorHealth::Healthy);
        FV_ASSERT(desc.calibration.calibrated);
        FV_ASSERT(desc.building_mapping.building_id.value() == building_id);
        FV_ASSERT(!desc.owner.component.empty());
        FV_ASSERT(desc.to_domain_sensor().online);
    }
    FV_ASSERT(mgr.registry().size() == 25U);
    FV_ASSERT(mgr.registry().find_by_building(domain::ids::BuildingId(building_id)).size() == 25U);
    FV_ASSERT(mgr.registry().find_by_floor(domain::ids::FloorId(1U)).size() == 13U);
    FV_ASSERT(mgr.registry().find_by_floor(domain::ids::FloorId(2U)).size() == 12U);
    FV_ASSERT(mgr.registry().find_by_type(UniversalSensorType::FireAlarm).size() == 1U);
    FV_ASSERT(!mgr.registry()
                   .find_within_radius(geometry::Point3D{0.0, 5.0, 3.0}, units::Distance(5.0))
                   .empty());
    FV_ASSERT(mgr.registry().health_summary().healthy == 25U);

    // 4. Ingest samples across sensor types: verify calibration math, quality, stats, duplicate rejection, and OOR bounds.
    wall_clk.advance_by(time::Duration::from_milliseconds(10));
    mono_clk.advance_by(time::Duration::from_milliseconds(10));

    SensorCalibration smoke_cal;
    smoke_cal.calibration_id = "smoke-gain-cal-v2";
    smoke_cal.gain = 2.0;
    smoke_cal.offset = 0.5;
    smoke_cal.min_valid_value = 0.0;
    smoke_cal.max_valid_value = 20.0;
    smoke_cal.calibrated_at = mono_clk.now();
    smoke_cal.expires_at =
        time::Timestamp(mono_clk.now().nanoseconds() + 60000000000ULL, time::ClockDomain::Steady);
    smoke_cal.calibrated = true;
    FV_ASSERT(mgr.update_calibration(domain::ids::SensorId(1000U), smoke_cal).ok());

    SensorSample s1;
    s1.sensor_id = domain::ids::SensorId(1000U); // Smoke
    s1.sequence = 1U;
    s1.raw_value = 1.5; // Calibrated -> 2.0 * 1.5 + 0.5 = 3.5
    s1.confidence = 0.96;
    s1.event_time = mono_clk.now();
    const auto r1 = mgr.ingest_sample(s1);
    FV_ASSERT(r1.ok());
    FV_ASSERT(r1.value().calibrated_value == 3.5);
    FV_ASSERT(r1.value().quality == SensorDataQuality::Good);
    FV_ASSERT(r1.value().confidence == 0.96);

    // Duplicate sequence rejected
    const auto dup = mgr.ingest_sample(s1);
    FV_ASSERT(!dup.ok());
    FV_ASSERT(dup.status().code == core::ErrorCode::AlreadyExists);

    // Out-of-range reading lowers confidence & degrades health
    SensorSample s_oor = s1;
    s_oor.sequence = 2U;
    s_oor.raw_value = 50.0; // Calibrated = 100.5 > 20.0
    s_oor.event_time = mono_clk.now();
    const auto r_oor = mgr.ingest_sample(s_oor);
    FV_ASSERT(r_oor.ok());
    FV_ASSERT(r_oor.value().quality == SensorDataQuality::OutOfRange);
    FV_ASSERT(r_oor.value().confidence < 0.3);
    FV_ASSERT(mgr.registry().find_by_id(domain::ids::SensorId(1000U)).value()->health() ==
              SensorHealth::Degraded);

    // Critical binary FireAlarm event escalation
    SensorSample alarm_s;
    alarm_s.sensor_id = domain::ids::SensorId(1018U); // FireAlarm (index 18)
    alarm_s.sequence = 1U;
    alarm_s.binary_state = true;
    alarm_s.confidence = 0.99;
    alarm_s.event_time = mono_clk.now();
    FV_ASSERT(mgr.ingest_sample(alarm_s).ok());

    const auto disp_cnt = bus.dispatch_pending();
    FV_ASSERT(disp_cnt > 0U);
    FV_ASSERT(bus_events.load() == publisher.published_count());
    FV_ASSERT(high_or_crit_events.load() >= 2U);

    // 5. Lifecycle transitions & invalid decommissioned rejections.
    const auto alarm_id = domain::ids::SensorId(1018U);
    FV_ASSERT(mgr.transition_sensor(alarm_id, SensorOperationalStatus::Maintenance).ok());
    FV_ASSERT(mgr.transition_sensor(alarm_id, SensorOperationalStatus::Decommissioned).ok());
    // Decommissioned is terminal
    FV_ASSERT(!mgr.transition_sensor(alarm_id, SensorOperationalStatus::Active).ok());
    alarm_s.sequence = 2U;
    FV_ASSERT(!mgr.ingest_sample(alarm_s).ok());

    // 6. Watchdog staleness & calibration expiration detection.
    mono_clk.advance_by(time::Duration::from_seconds(10)); // > 2 * 4000ms reading age
    const std::size_t changed = mgr.evaluate_watchdogs();
    FV_ASSERT(changed > 0U);
    FV_ASSERT(mgr.registry().find_by_id(domain::ids::SensorId(1000U)).value()->health() ==
              SensorHealth::Offline);

    // 7. Validation failure reporting & custom factory creator extensibility.
    {
        SensorCreationSpec bad = make_spec(0U, UniversalSensorType::CO2);
        const auto bad_res = mgr.provision_sensor(bad);
        FV_ASSERT(!bad_res.ok());
        FV_ASSERT(bad_res.status().message.find("SENS-001") != std::string::npos);

        FV_ASSERT(mgr.factory()
                      .register_custom_creator(
                          UniversalSensorType::ThermalCamera,
                          [](const UniversalSensorDescriptor& d)
                              -> core::Result<std::shared_ptr<ISensor>> {
                              return std::static_pointer_cast<ISensor>(
                                  std::make_shared<CustomTaggedSensor>(d));
                          })
                      .ok());
        FV_ASSERT(mgr.factory().has_custom_creator(UniversalSensorType::ThermalCamera));
        const auto custom_res = mgr.provision_sensor(
            make_spec(2500U, UniversalSensorType::ThermalCamera, building_id));
        FV_ASSERT(custom_res.ok());
        FV_ASSERT(std::dynamic_pointer_cast<CustomTaggedSensor>(custom_res.value()) != nullptr);
    }

    // 8. Binary serialization, JSON export, corruption rejection & atomic persistence.
    {
        const auto smoke_desc =
            mgr.registry().find_by_id(domain::ids::SensorId(1000U)).value()->descriptor();
        const auto desc_bytes = SensorBinaryCodec::serialize_descriptor(smoke_desc);
        const auto desc_back = SensorBinaryCodec::deserialize_descriptor(desc_bytes);
        FV_ASSERT(desc_back.ok());
        FV_ASSERT(desc_back.value() == smoke_desc);

        auto corrupted = desc_bytes;
        corrupted[corrupted.size() / 2U] ^= 0x5AU;
        FV_ASSERT(!SensorBinaryCodec::deserialize_descriptor(corrupted).ok());

        const auto smp_bytes = SensorBinaryCodec::serialize_sample(r1.value());
        const auto smp_back = SensorBinaryCodec::deserialize_sample(smp_bytes);
        FV_ASSERT(smp_back.ok());
        FV_ASSERT(smp_back.value() == r1.value());

        const std::string json = SensorJsonCodec::serialize_registry_json(mgr.registry().list_descriptors());
        FV_ASSERT(json.find("\"FireAlarm\"") != std::string::npos);

        const std::filesystem::path snap_path =
            std::filesystem::current_path() / "phase3_1_sensor_snapshot_test.bin";
        std::error_code ec;
        (void)std::filesystem::remove(snap_path, ec);
        FV_ASSERT(mgr.save_snapshot(snap_path).ok());

        UniversalSensorManager restored_mgr(fw_cfg, sync_tp, nullptr);
        FV_ASSERT(restored_mgr.restore_snapshot(snap_path).ok());
        FV_ASSERT(restored_mgr.registry().size() == mgr.registry().size());
        (void)std::filesystem::remove(snap_path, ec);
    }

    // 9. Concurrency & profiling benchmark (multi-thread intake + concurrent registry queries).
    {
        diagnostics::PerformanceProfiler profiler(4096U, &sync_tp);
        UniversalSensorManager mt_mgr(fw_cfg, sync_tp, nullptr);
        for (int k = 0; k < 4; ++k) {
            FV_ASSERT(mt_mgr.provision_sensor(make_spec(3000U + static_cast<std::uint64_t>(k),
                                                        UniversalSensorType::Temperature, building_id))
                          .ok());
        }

        std::vector<std::thread> threads;
        for (int w = 0; w < 4; ++w) {
            threads.emplace_back([&, w]() {
                for (std::uint64_t seq = 1U; seq <= 250U; ++seq) {
                    SensorSample smp;
                    smp.sensor_id =
                        domain::ids::SensorId(3000U + static_cast<std::uint64_t>(w));
                    smp.sequence = seq;
                    smp.raw_value = 295.0 + static_cast<double>(seq % 20U);
                    smp.confidence = 0.95;
                    smp.event_time = mono_clk.now();
                    FV_ASSERT(mt_mgr.ingest_sample(smp).ok());
                }
            });
        }
        for (int r = 0; r < 2; ++r) {
            threads.emplace_back([&]() {
                for (int q = 0; q < 100; ++q) {
                    const auto found = mt_mgr.registry().find_by_building(
                        domain::ids::BuildingId(building_id));
                    FV_ASSERT(found.size() == 4U);
                }
            });
        }
        {
            diagnostics::ScopedProfile prof(profiler, diagnostics::ProfileCategory::QueryTime,
                                            "Phase3.1_ConcurrentSensorOps");
            for (auto& th : threads) {
                th.join();
            }
        }
        FV_ASSERT(mt_mgr.registry().find_by_id(domain::ids::SensorId(3000U)).value()
                      ->statistics()
                      .samples_accepted == 250U);
        const auto sum = profiler.summarize(diagnostics::ProfileCategory::QueryTime);
        std::cout << "Phase 3.1 Universal Sensor Framework Test Passed: types=" << types.size()
                  << ", concurrent_ops_ns=" << sum.total_latency.nanoseconds() << '\n';
    }

    return 0;
}
