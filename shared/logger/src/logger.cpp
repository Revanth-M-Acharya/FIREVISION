#if defined(__QNXNTO__) && !defined(_QNX_SOURCE)
#define _QNX_SOURCE
#endif
#if !defined(__APPLE__) && (!defined(_POSIX_C_SOURCE) || (_POSIX_C_SOURCE < 200809L))
#undef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "firevision/logger/logger.hpp"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <thread>
#include <time.h>

namespace firevision::logger {

namespace {

std::string format_utc_timestamp() {
    const auto now = std::chrono::system_clock::now();
    const auto time_t_now = std::chrono::system_clock::to_time_t(now);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) %
                    std::chrono::seconds(1);

    std::tm utc_tm{};
    ::gmtime_r(&time_t_now, &utc_tm);

    std::ostringstream oss;
    oss << std::put_time(&utc_tm, "%Y-%m-%dT%H:%M:%S") << '.' << std::setw(3) << std::setfill('0')
        << ms.count() << 'Z';
    return oss.str();
}

std::string current_thread_id_string() {
    std::ostringstream oss;
    oss << std::this_thread::get_id();
    return oss.str();
}

} // namespace

void ConsoleLogSink::write(const LogRecord& record, const std::string& formatted_line) {
    if (record.level == LogLevel::Error || record.level == LogLevel::Warn) {
        std::cerr << formatted_line << '\n';
    } else {
        std::cout << formatted_line << '\n';
    }
}

FileLogSink::FileLogSink(const std::string& file_path) {
    if (file_path.empty()) {
        return;
    }
    const std::filesystem::path path(file_path);
    const std::filesystem::path parent = path.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        (void)std::filesystem::create_directories(parent, ec);
    }
    stream_.open(path, std::ios::app);
}

bool FileLogSink::is_open() const noexcept {
    return stream_.is_open();
}

void FileLogSink::write(const LogRecord& /*record*/, const std::string& formatted_line) {
    if (stream_.is_open()) {
        stream_ << formatted_line << '\n';
        stream_.flush();
    }
}

Logger::Logger(std::string service_name, LogLevel min_level)
    : service_name_(std::move(service_name)), min_level_(min_level) {}

void Logger::set_min_level(LogLevel level) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    min_level_ = level;
}

LogLevel Logger::min_level() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return min_level_;
}

void Logger::add_sink(std::shared_ptr<ILogSink> sink) {
    if (!sink) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    sinks_.push_back(std::move(sink));
}

void Logger::log(LogLevel level, const std::string& event, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (static_cast<std::uint8_t>(level) < static_cast<std::uint8_t>(min_level_)) {
        return;
    }

    LogRecord record;
    record.level = level;
    record.service_name = service_name_;
    record.event = event;
    record.timestamp_iso = format_utc_timestamp();
    record.thread_id = current_thread_id_string();
    record.message = message;

    const std::string formatted = format_record(record);
    for (const auto& sink : sinks_) {
        sink->write(record, formatted);
    }
}

void Logger::log_startup(const std::string& detail) {
    log(LogLevel::Info, "Startup", detail);
}

void Logger::log_shutdown(const std::string& detail) {
    log(LogLevel::Info, "Shutdown", detail);
}

void Logger::log_config_loaded(const std::string& source) {
    log(LogLevel::Info, "ConfigurationLoaded", source);
}

void Logger::log_ipc_started(const std::string& endpoint) {
    log(LogLevel::Info, "IPCStarted", endpoint);
}

void Logger::log_heartbeat(std::uint64_t uptime_ms) {
    log(LogLevel::Info, "Heartbeat", "uptime_ms=" + std::to_string(uptime_ms));
}

void Logger::warn(const std::string& event, const std::string& message) {
    log(LogLevel::Warn, event, message);
}

void Logger::error(const std::string& event, const std::string& message) {
    log(LogLevel::Error, event, message);
}

std::string Logger::format_record(const LogRecord& record) {
    std::ostringstream oss;
    oss << '[' << to_string(record.level) << "] " << record.service_name << " | " << record.event
        << " | ts=" << record.timestamp_iso << " | tid=" << record.thread_id;
    if (!record.message.empty()) {
        oss << " | " << record.message;
    }
    return oss.str();
}

} // namespace firevision::logger
