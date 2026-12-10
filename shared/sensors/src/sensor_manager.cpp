#include "firevision/sensors/sensor_manager.hpp"

namespace firevision::sensors {

UniversalSensorManager::UniversalSensorManager(SensorFrameworkConfig config,
                                               const time::TimeProvider& time_provider,
                                               ISensorEventPublisher* event_publisher)
    : config_(std::move(config)),
      time_provider_(time_provider),
      publisher_(event_publisher != nullptr ? event_publisher : &fallback_publisher_),
      registry_(config_.max_sensors) {}

core::Result<std::shared_ptr<ISensor>> UniversalSensorManager::provision_sensor(
    SensorCreationSpec spec) {
    if (spec.owner.component.empty()) {
        spec.owner = config_.default_owner;
    }
    if (spec.max_reading_age.count() <= 0) {
        spec.max_reading_age = config_.default_max_reading_age;
    }
    const time::Timestamp now = time_provider_.steady_clock().now();
    auto created_res = factory_.create(spec, now);
    if (!created_res.ok()) {
        return created_res.status();
    }

    std::shared_ptr<ISensor> sensor = created_res.value();
    if (config_.auto_activate_on_register &&
        sensor->status() == SensorOperationalStatus::Provisioned) {
        const core::Status tr_st = sensor->transition_to(SensorOperationalStatus::Active, now);
        if (!tr_st.ok()) {
            return tr_st;
        }
    }

    const core::Status reg_st = registry_.register_sensor(sensor);
    if (!reg_st.ok()) {
        return reg_st;
    }

    if (config_.publish_events) {
        publisher_->on_sensor_registered(sensor->descriptor());
    }
    return sensor;
}

core::Status UniversalSensorManager::remove_sensor(domain::ids::SensorId id) {
    const auto existing = registry_.find_by_id(id);
    if (!existing.ok()) {
        return existing.status();
    }
    const UniversalSensorType stype = existing.value()->type();
    const core::Status unreg_st = registry_.unregister_sensor(id);
    if (!unreg_st.ok()) {
        return unreg_st;
    }
    if (config_.publish_events) {
        publisher_->on_sensor_removed(id, stype, time_provider_.steady_clock().now());
    }
    return core::Status::success();
}

core::Status UniversalSensorManager::transition_sensor(domain::ids::SensorId id,
                                                         SensorOperationalStatus target) {
    const auto found = registry_.find_by_id(id);
    if (!found.ok()) {
        return found.status();
    }
    const SensorOperationalStatus prev = found.value()->status();
    const core::Status st = found.value()->transition_to(target, time_provider_.steady_clock().now());
    if (st.ok() && config_.publish_events) {
        publisher_->on_lifecycle_changed(found.value()->descriptor(), prev);
    }
    return st;
}

core::Status UniversalSensorManager::update_calibration(domain::ids::SensorId id,
                                                          const SensorCalibration& calibration) {
    const auto found = registry_.find_by_id(id);
    if (!found.ok()) {
        return found.status();
    }
    const SensorHealth prev_health = found.value()->health();
    const core::Status st =
        found.value()->apply_calibration(calibration, time_provider_.steady_clock().now());
    if (st.ok() && config_.publish_events) {
        const UniversalSensorDescriptor desc = found.value()->descriptor();
        publisher_->on_calibration_updated(desc);
        if (desc.health != prev_health) {
            publisher_->on_health_changed(desc, prev_health);
        }
    }
    return st;
}

core::Result<SensorSample> UniversalSensorManager::ingest_sample(SensorSample sample) {
    const auto found = registry_.find_by_id(sample.sensor_id);
    if (!found.ok()) {
        return found.status();
    }
    std::shared_ptr<ISensor> sensor = found.value();
    const SensorHealth prev_health = sensor->health();
    const time::Timestamp now = time_provider_.steady_clock().now();
    const auto res = sensor->ingest_sample(std::move(sample), now);
    if (!res.ok()) {
        return res.status();
    }
    if (config_.publish_events) {
        const UniversalSensorDescriptor desc = sensor->descriptor();
        publisher_->on_sample_ingested(desc, res.value());
        sensor->record_event_published();
        if (desc.health != prev_health) {
            publisher_->on_health_changed(desc, prev_health);
        }
    }
    return res.value();
}

std::size_t UniversalSensorManager::evaluate_watchdogs() {
    std::lock_guard<std::mutex> lock(op_mutex_);
    const time::Timestamp now = time_provider_.steady_clock().now();
    std::size_t degraded_or_changed = 0U;
    const auto descs = registry_.list_descriptors();
    for (const auto& d : descs) {
        const auto found = registry_.find_by_id(d.id);
        if (!found.ok()) {
            continue;
        }
        const SensorHealth prev = found.value()->health();
        const SensorHealth next = found.value()->evaluate_watchdog(now);
        if (next != prev) {
            ++degraded_or_changed;
            if (config_.publish_events) {
                publisher_->on_health_changed(found.value()->descriptor(), prev);
            }
        }
    }
    return degraded_or_changed;
}

core::Status UniversalSensorManager::save_snapshot(const std::filesystem::path& path) const {
    const SensorRegistryFileStore store;
    return store.save(path, registry_.list_descriptors());
}

core::Status UniversalSensorManager::restore_snapshot(const std::filesystem::path& path) {
    const SensorRegistryFileStore store;
    const auto loaded = store.load(path);
    if (!loaded.ok()) {
        return loaded.status();
    }

    std::lock_guard<std::mutex> lock(op_mutex_);
    registry_.clear();
    for (const auto& desc : loaded.value()) {
        auto sensor = std::make_shared<ManagedSensor>(desc, config_.sample_history_capacity);
        const core::Status reg_st = registry_.register_sensor(sensor);
        if (!reg_st.ok()) {
            return reg_st;
        }
    }
    return core::Status::success();
}

} // namespace firevision::sensors
