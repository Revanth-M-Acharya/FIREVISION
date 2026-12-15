#include "firevision/ipc/service_runner.hpp"

#include <atomic>
#include <csignal>
#include <filesystem>
#include <memory>
#include <utility>

namespace firevision::ipc {

namespace {

std::atomic<bool> g_signal_stop_requested{false};

void handle_posix_signal(int /*sig*/) noexcept {
    g_signal_stop_requested.store(true, std::memory_order_relaxed);
}

logger::LogLevel parse_log_level(const std::string& level_str) noexcept {
    if (level_str == "DEBUG") {
        return logger::LogLevel::Debug;
    }
    if (level_str == "WARN") {
        return logger::LogLevel::Warn;
    }
    if (level_str == "ERROR") {
        return logger::LogLevel::Error;
    }
    return logger::LogLevel::Info;
}

} // namespace

ManagedService::ManagedService(std::string service_name, std::string attach_suffix)
    : lifecycle_(std::move(service_name)),
      attach_suffix_(std::move(attach_suffix)),
      logger_(lifecycle_.name()),
      dispatcher_(lifecycle_) {
    logger_.add_sink(std::make_shared<logger::ConsoleLogSink>());
}

core::Status ManagedService::start(std::unique_ptr<IIpcServer> ipc_server) {
    return start(std::string{}, std::move(ipc_server));
}

core::Status ManagedService::start(const std::string& config_path,
                                   std::unique_ptr<IIpcServer> ipc_server) {
    lifecycle_.mark_starting();
    logger_.log_startup("Initializing " + lifecycle_.name());

    std::filesystem::path resolved_config_path;
    const std::filesystem::path requested_path(config_path);
    const std::string requested_generic = requested_path.lexically_normal().generic_string();
    const bool is_default_alias = config_path.empty() ||
                                  requested_generic == config::ConfigLocator::kDefaultConfigFileName ||
                                  requested_generic ==
                                      (std::filesystem::path("config") /
                                       config::ConfigLocator::kDefaultConfigFileName)
                                          .generic_string();

    if (!config_path.empty() && config::ConfigLocator::exists(requested_path)) {
        resolved_config_path = requested_path;
    } else if (is_default_alias) {
        const auto located = config::ConfigLocator::find(config::ConfigLocator::kDefaultConfigFileName);
        if (!located.ok()) {
            logger_.error("ConfigLoadFailed", located.status().message);
            lifecycle_.mark_failed();
            return located.status();
        }
        resolved_config_path = located.value();
    } else {
        resolved_config_path = requested_path;
    }

    const auto cfg_res = config::ConfigLoader::load_path(resolved_config_path);
    if (!cfg_res.ok()) {
        logger_.error("ConfigLoadFailed", cfg_res.status().message);
        lifecycle_.mark_failed();
        return cfg_res.status();
    }

    const core::Status valid =
        config::ConfigLoader::validate(cfg_res.value(), config::ConfigSchema::default_service_schema());
    if (!valid.ok()) {
        logger_.error("ConfigValidationFailed", valid.message);
        lifecycle_.mark_failed();
        return valid;
    }

    config_ = cfg_res.value();
    const auto level_res = config_.get_string("log_level");
    if (level_res.ok()) {
        logger_.set_min_level(parse_log_level(level_res.value()));
    }

    const auto hb_res = config_.get_uint32("heartbeat_interval_ms");
    if (hb_res.ok()) {
        heartbeat_interval_ms_ = hb_res.value();
    }

    const auto file_enabled = config_.get_bool("log_file_enabled");
    if (file_enabled.ok() && file_enabled.value()) {
        const auto log_path = config_.get_string("log_file_path");
        if (log_path.ok()) {
            const std::filesystem::path normalized_log_path(log_path.value());
            auto file_sink = std::make_shared<logger::FileLogSink>(normalized_log_path.string());
            if (file_sink->is_open()) {
                logger_.add_sink(std::move(file_sink));
            } else {
                logger_.warn("LogFileUnavailable",
                             "Could not open log file: " + normalized_log_path.generic_string());
            }
        }
    }

    logger_.log_config_loaded(resolved_config_path.generic_string());

    const core::Status hook_status = on_configure(config_);
    if (!hook_status.ok()) {
        logger_.error("ServiceConfigureFailed", hook_status.message);
        lifecycle_.mark_failed();
        return hook_status;
    }

    if (!ipc_server) {
        const auto err =
            core::Status::failure(core::ErrorCode::InvalidArgument, "IPC server instance is null");
        logger_.error("IPCStartFailed", err.message);
        lifecycle_.mark_failed();
        return err;
    }

    std::string ns = config_.get_string("ipc_namespace").value();
    while (!ns.empty() && ns.front() == '/') {
        ns.erase(ns.begin());
    }
    while (!ns.empty() && ns.back() == '/') {
        ns.pop_back();
    }
    const std::string endpoint = ns.empty() ? attach_suffix_ : (ns + "/" + attach_suffix_);
    const core::Status ipc_status = ipc_server->start(endpoint);
    if (!ipc_status.ok()) {
        logger_.error("IPCStartFailed", ipc_status.message);
        lifecycle_.mark_failed();
        return ipc_status;
    }

    ipc_server_ = std::move(ipc_server);
    logger_.log_ipc_started(endpoint);
#ifdef __QNXNTO__
    logger_.log(logger::LogLevel::Info, "QnxNameAttached", "/dev/name/local/" + endpoint);
#endif
    lifecycle_.mark_healthy();
    last_heartbeat_uptime_ms_ = lifecycle_.uptime_ms();
    return core::Status::success();
}

core::Status ManagedService::step(std::uint32_t poll_timeout_ms) {
    if (!lifecycle_.is_running() || ipc_server_ == nullptr) {
        return core::Status::failure(core::ErrorCode::NotInitialized, "Service not running");
    }

    const core::Status poll_status = ipc_server_->poll_once(
        [this](const void* req, std::size_t req_len, void* rep, std::size_t rep_cap,
               std::size_t& out_len) {
            return dispatcher_.dispatch(req, req_len, rep, rep_cap, out_len);
        },
        poll_timeout_ms);

    if (!poll_status.ok() && poll_status.code != core::ErrorCode::Timeout) {
        logger_.warn("IPCPollWarning", poll_status.message);
    }

    on_tick();

    const std::uint64_t now_uptime = lifecycle_.uptime_ms();
    if (now_uptime - last_heartbeat_uptime_ms_ >= heartbeat_interval_ms_) {
        logger_.log_heartbeat(now_uptime);
        last_heartbeat_uptime_ms_ = now_uptime;
    }

    return core::Status::success();
}

void ManagedService::stop() noexcept {
    lifecycle_.request_shutdown();
    on_shutdown();
    if (ipc_server_ != nullptr) {
        ipc_server_->stop();
        ipc_server_.reset();
    }
    lifecycle_.mark_stopped();
    logger_.log_shutdown("Graceful shutdown complete");
}

const core::ServiceLifecycle& ManagedService::lifecycle() const noexcept {
    return lifecycle_;
}

logger::Logger& ManagedService::logger() noexcept {
    return logger_;
}

const config::ConfigStore& ManagedService::config() const noexcept {
    return config_;
}

ServiceMessageDispatcher& ManagedService::dispatcher() noexcept {
    return dispatcher_;
}

core::Status ManagedService::on_configure(const config::ConfigStore& /*store*/) {
    return core::Status::success();
}

void ManagedService::on_tick() {}

void ManagedService::on_shutdown() noexcept {}

int run_native_service_main(ManagedService& service, int argc, char* argv[]) {
    g_signal_stop_requested.store(false, std::memory_order_relaxed);
    std::signal(SIGINT, handle_posix_signal);
    std::signal(SIGTERM, handle_posix_signal);

    if (argc > 0 && argv != nullptr && argv[0] != nullptr) {
        config::ConfigLocator::set_executable_hint(argv[0]);
    }

    auto server_res = create_qnx_ipc_server();
    if (!server_res.ok()) {
        service.logger().error("QnxIpcUnavailable", server_res.status().message);
        return 1;
    }

    const core::Status start_status =
        (argc > 1 && argv != nullptr && argv[1] != nullptr && argv[1][0] != '\0')
            ? service.start(std::string(argv[1]), std::move(server_res.value()))
            : service.start(std::move(server_res.value()));
    if (!start_status.ok()) {
        service.stop();
        return 1;
    }

    while (!g_signal_stop_requested.load(std::memory_order_relaxed) &&
           !service.lifecycle().shutdown_requested()) {
        (void)service.step(kDefaultPollTimeoutMs);
    }

    service.stop();
    return 0;
}

} // namespace firevision::ipc
