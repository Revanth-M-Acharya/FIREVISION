#include "test_harness.hpp"

#include <string>

#include "firevision/config/config.hpp"

int main() {
    using namespace firevision::config;

    // 1. Load repository development.conf and validate against default schema.
    const auto dev_res = ConfigLoader::load_file(std::string(FIREVISION_SOURCE_DIR) + "/config/development.conf");
    FV_ASSERT(dev_res.ok());

    const auto& store = dev_res.value();
    const auto valid = ConfigLoader::validate(store, ConfigSchema::default_service_schema());
    FV_ASSERT(valid.ok());

    FV_ASSERT(store.get_string("environment").value() == "development");
    FV_ASSERT(store.get_uint32("heartbeat_interval_ms").value() == 1000U);
    FV_ASSERT(store.get_bool("log_file_enabled").value() == false);

    // 2. Flat JSON parsing & validation (future JSON configuration support).
    const std::string json_cfg = R"({
        "environment": "validation",
        "log_level": "DEBUG",
        "heartbeat_interval_ms": 500,
        "heartbeat_timeout_ms": 1500,
        "ipc_namespace": "firevision/val",
        "log_file_enabled": false
    })";
    const auto json_res = ConfigLoader::parse_flat_json(json_cfg);
    FV_ASSERT(json_res.ok());
    FV_ASSERT(ConfigLoader::validate(json_res.value(), ConfigSchema::default_service_schema()).ok());

    // 3. Invalid config must fail validation cleanly.
    ConfigStore bad_store = store;
    bad_store.set("heartbeat_interval_ms", "10"); // Below min 100
    const auto range_fail = ConfigLoader::validate(bad_store, ConfigSchema::default_service_schema());
    FV_ASSERT(!range_fail.ok());
    FV_ASSERT(range_fail.code == firevision::core::ErrorCode::ConfigValidationFailed);

    // 4. Non-existent file must fail cleanly.
    const auto missing_res = ConfigLoader::load_file("config/does_not_exist.conf");
    FV_ASSERT(!missing_res.ok());
    FV_ASSERT(missing_res.status().code == firevision::core::ErrorCode::ConfigLoadFailed);

    return 0;
}
