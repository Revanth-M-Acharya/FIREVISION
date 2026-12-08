#ifndef FIREVISION_LOGGER_LOGGER_HPP
#define FIREVISION_LOGGER_LOGGER_HPP

#include <cstdint>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace firevision::logger {

enum class LogLevel : std::uint8_t {
    Debug = 0U,
    Info = 1U,
    Warn = 2U,
    Error = 3U
};

inline constexpr const char* to_string(LogLevel level) noexcept {
    switch (level) {
        case LogLevel::Debug:
            return "DEBUG";
        case LogLevel::Info:
            return "INFO";
        case LogLevel::Warn:
            return "WARN";
        case LogLevel::Error:
            return "ERROR";
    }
    return "UNKNOWN";
}

struct LogRecord {
    LogLevel level{LogLevel::Info};
    std::string service_name{};
    std::string event{};
    std::string timestamp_iso{};
    std::string thread_id{};
    std::string message{};
};

class ILogSink {
public:
    virtual ~ILogSink() = default;
    virtual void write(const LogRecord& record, const std::string& formatted_line) = 0;
};

class ConsoleLogSink final : public ILogSink {
public:
    void write(const LogRecord& record, const std::string& formatted_line) override;
};

class FileLogSink final : public ILogSink {
public:
    explicit FileLogSink(const std::string& file_path);
    ~FileLogSink() override = default;

    [[nodiscard]] bool is_open() const noexcept;
    void write(const LogRecord& record, const std::string& formatted_line) override;

private:
    std::ofstream stream_;
};

// Thread-safe structured logger supporting console, file, and custom sinks.
class Logger {
public:
    explicit Logger(std::string service_name, LogLevel min_level = LogLevel::Info);

    void set_min_level(LogLevel level) noexcept;
    [[nodiscard]] LogLevel min_level() const noexcept;
    void add_sink(std::shared_ptr<ILogSink> sink);

    void log(LogLevel level, const std::string& event, const std::string& message);

    void log_startup(const std::string& detail = "Service starting");
    void log_shutdown(const std::string& detail = "Service shutting down");
    void log_config_loaded(const std::string& source);
    void log_ipc_started(const std::string& endpoint);
    void log_heartbeat(std::uint64_t uptime_ms);
    void warn(const std::string& event, const std::string& message);
    void error(const std::string& event, const std::string& message);

    [[nodiscard]] static std::string format_record(const LogRecord& record);

private:
    std::string service_name_;
    LogLevel min_level_;
    mutable std::mutex mutex_;
    std::vector<std::shared_ptr<ILogSink>> sinks_;
};

} // namespace firevision::logger

#endif // FIREVISION_LOGGER_LOGGER_HPP
