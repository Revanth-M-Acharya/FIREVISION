#if defined(__QNXNTO__) && !defined(_QNX_SOURCE)
#define _QNX_SOURCE
#endif
#if !defined(_WIN32) && !defined(__APPLE__) && (!defined(_POSIX_C_SOURCE) || (_POSIX_C_SOURCE < 200809L))
#undef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "test_harness.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include "firevision/config/config.hpp"

namespace {

void set_test_env(const char* name, const char* value) {
#if defined(_WIN32)
    ::_putenv_s(name, value != nullptr ? value : "");
#else
    if (value == nullptr) {
        ::unsetenv(name);
    } else {
        ::setenv(name, value, 1);
    }
#endif
}

struct ScopedEnvGuard {
    std::string key;
    std::string prev_value;
    bool had_prev{false};

    explicit ScopedEnvGuard(std::string env_key) : key(std::move(env_key)) {
        const char* cur = std::getenv(key.c_str());
        if (cur != nullptr) {
            had_prev = true;
            prev_value = cur;
        }
    }

    ~ScopedEnvGuard() {
        set_test_env(key.c_str(), had_prev ? prev_value.c_str() : nullptr);
    }
};

} // namespace

int main() {
    using namespace firevision::config;

    // 1. Locate and load repository/deployed development.conf via ConfigLocator.
    const auto located_cfg = ConfigLocator::find();
    FV_ASSERT(located_cfg.ok());
    FV_ASSERT(ConfigLocator::exists(located_cfg.value()));
    FV_ASSERT(!ConfigLocator::exists(located_cfg.value().parent_path()));

    const auto dev_res = ConfigLoader::load_path(located_cfg.value());
    FV_ASSERT(dev_res.ok());

    const auto& store = dev_res.value();
    const auto valid = ConfigLoader::validate(store, ConfigSchema::default_service_schema());
    FV_ASSERT(valid.ok());

    FV_ASSERT(store.get_string("environment").value() == "development");
    FV_ASSERT(store.get_uint32("heartbeat_interval_ms").value() == 1000U);
    FV_ASSERT(store.get_bool("log_file_enabled").value() == false);

    // 2. Verify ConfigLocator search priority (FIREVISION_CONFIG override wins first).
    {
        ScopedEnvGuard env_guard(ConfigLocator::kConfigEnvVar);
        const std::filesystem::path override_path =
            std::filesystem::current_path() / "phase1_config_override_test.conf";
        {
            std::ofstream ofs(override_path);
            FV_ASSERT(ofs.is_open());
            ofs << "environment = validation\n";
            ofs << "log_level = DEBUG\n";
            ofs << "heartbeat_interval_ms = 250\n";
            ofs << "heartbeat_timeout_ms = 900\n";
            ofs << "ipc_namespace = firevision/override\n";
            ofs << "log_file_enabled = false\n";
        }
        set_test_env(ConfigLocator::kConfigEnvVar, override_path.string().c_str());

        const auto search_paths = ConfigLocator::defaultSearchPaths();
        FV_ASSERT(!search_paths.empty());
        FV_ASSERT(search_paths.front().lexically_normal() == override_path.lexically_normal());

        const auto env_found = ConfigLocator::find();
        FV_ASSERT(env_found.ok());
        FV_ASSERT(env_found.value().lexically_normal() == override_path.lexically_normal());

        const auto loaded_override = ConfigLoader::load_located();
        FV_ASSERT(loaded_override.ok());
        FV_ASSERT(loaded_override.value().get_string("ipc_namespace").value() ==
                  "firevision/override");

        std::error_code ec;
        (void)std::filesystem::remove(override_path, ec);
    }

    // 3. Flat JSON parsing & validation (future JSON configuration support).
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

    // 4. Invalid config must fail validation cleanly.
    ConfigStore bad_store = store;
    bad_store.set("heartbeat_interval_ms", "10"); // Below min 100
    const auto range_fail = ConfigLoader::validate(bad_store, ConfigSchema::default_service_schema());
    FV_ASSERT(!range_fail.ok());
    FV_ASSERT(range_fail.code == firevision::core::ErrorCode::ConfigValidationFailed);

    // 5. Non-existent file must fail cleanly with rich diagnostics.
    const auto missing_res = ConfigLoader::load_file("config/does_not_exist.conf");
    FV_ASSERT(!missing_res.ok());
    FV_ASSERT(missing_res.status().code == firevision::core::ErrorCode::ConfigLoadFailed);
    const std::string& diag = missing_res.status().message;
    FV_ASSERT(diag.find("Attempted:") != std::string::npos);
    FV_ASSERT(diag.find("Current working directory:") != std::string::npos);
    FV_ASSERT(diag.find("Executable directory:") != std::string::npos);
    FV_ASSERT(diag.find("Environment variable:") != std::string::npos);
    FV_ASSERT(diag.find("QNX target OS:") != std::string::npos);
    FV_ASSERT(diag.find("Host OS:") != std::string::npos);

    return 0;
}
