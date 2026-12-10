#include "firevision/sensors/sensor_configuration.hpp"

namespace firevision::sensors {

core::Result<SensorFrameworkConfig> SensorConfigLoader::from_config_store(
    const config::ConfigStore& store) {
    SensorFrameworkConfig cfg;

    if (store.contains("sensor_max_count")) {
        const auto res = store.get_uint32("sensor_max_count");
        if (!res.ok()) {
            return res.status();
        }
        cfg.max_sensors = res.value();
    }
    if (store.contains("sensor_history_capacity")) {
        const auto res = store.get_uint32("sensor_history_capacity");
        if (!res.ok()) {
            return res.status();
        }
        cfg.sample_history_capacity = res.value();
    }
    if (store.contains("sensor_max_reading_age_ms")) {
        const auto res = store.get_uint32("sensor_max_reading_age_ms");
        if (!res.ok()) {
            return res.status();
        }
        cfg.default_max_reading_age = std::chrono::milliseconds(res.value());
    }
    if (store.contains("sensor_calibration_ttl_ms")) {
        const auto res = store.get_uint32("sensor_calibration_ttl_ms");
        if (!res.ok()) {
            return res.status();
        }
        cfg.default_calibration_ttl = std::chrono::milliseconds(res.value());
    }
    if (store.contains("sensor_publish_events")) {
        const auto res = store.get_bool("sensor_publish_events");
        if (!res.ok()) {
            return res.status();
        }
        cfg.publish_events = res.value();
    }
    if (store.contains("sensor_auto_activate")) {
        const auto res = store.get_bool("sensor_auto_activate");
        if (!res.ok()) {
            return res.status();
        }
        cfg.auto_activate_on_register = res.value();
    }
    if (store.contains("sensor_owner_component")) {
        const auto res = store.get_string("sensor_owner_component");
        if (!res.ok()) {
            return res.status();
        }
        cfg.default_owner.component = res.value();
    }
    if (store.contains("sensor_owner_instance")) {
        const auto res = store.get_string("sensor_owner_instance");
        if (!res.ok()) {
            return res.status();
        }
        cfg.default_owner.service_instance = res.value();
    }

    const core::Status valid = validate(cfg);
    if (!valid.ok()) {
        return valid;
    }
    return cfg;
}

core::Result<SensorFrameworkConfig> SensorConfigLoader::load_file(
    const std::filesystem::path& path) {
    const auto store_res = config::ConfigLoader::load_path(path);
    if (!store_res.ok()) {
        return store_res.status();
    }
    return from_config_store(store_res.value());
}

core::Status SensorConfigLoader::validate(const SensorFrameworkConfig& cfg) {
    if (cfg.max_sensors == 0U || cfg.max_sensors > kMaxUniversalSensors) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "sensor_max_count must be in [1, kMaxUniversalSensors]");
    }
    if (cfg.sample_history_capacity == 0U || cfg.sample_history_capacity > 4096U) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "sensor_history_capacity must be in [1, 4096]");
    }
    if (cfg.default_max_reading_age.count() <= 0) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "sensor_max_reading_age_ms must be positive");
    }
    if (cfg.default_calibration_ttl.count() <= 0) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "sensor_calibration_ttl_ms must be positive");
    }
    if (cfg.default_owner.component.empty()) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "sensor_owner_component must be non-empty");
    }
    return core::Status::success();
}

} // namespace firevision::sensors
