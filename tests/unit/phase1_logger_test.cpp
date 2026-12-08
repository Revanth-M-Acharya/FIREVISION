#include "test_harness.hpp"

#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "firevision/logger/logger.hpp"

namespace {

class MemoryLogSink final : public firevision::logger::ILogSink {
public:
    void write(const firevision::logger::LogRecord& record,
               const std::string& formatted_line) override {
        records.push_back(record);
        lines.push_back(formatted_line);
    }

    std::vector<firevision::logger::LogRecord> records;
    std::vector<std::string> lines;
};

} // namespace

int main() {
    using namespace firevision::logger;

    Logger logger("TestLoggerService", LogLevel::Info);
    auto mem_sink = std::make_shared<MemoryLogSink>();
    logger.add_sink(mem_sink);

    // Debug should be filtered at Info level.
    logger.log(LogLevel::Debug, "DebugEvent", "Should be filtered");
    FV_ASSERT(mem_sink->records.empty());

    logger.log_startup("Booting");
    logger.log_config_loaded("config/development.conf");
    logger.log_ipc_started("firevision/dev/logger");
    logger.log_heartbeat(42U);
    logger.warn("LowDisk", "Threshold approaching");
    logger.error("IpcDrop", "Message rejected");
    logger.log_shutdown("Done");

    FV_ASSERT(mem_sink->records.size() == 7U);
    FV_ASSERT(mem_sink->lines[0].find("[INFO] TestLoggerService | Startup | ts=") == 0U);
    FV_ASSERT(mem_sink->lines[0].find(" | tid=") != std::string::npos);
    FV_ASSERT(mem_sink->lines[4].find("[WARN] TestLoggerService | LowDisk") == 0U);
    FV_ASSERT(mem_sink->lines[5].find("[ERROR] TestLoggerService | IpcDrop") == 0U);

    // File sink test.
    const std::string temp_log = "phase1_logger_test_tmp.log";
    std::remove(temp_log.c_str());
    {
        auto file_sink = std::make_shared<FileLogSink>(temp_log);
        FV_ASSERT(file_sink->is_open());
        Logger file_logger("FileTest", LogLevel::Info);
        file_logger.add_sink(file_sink);
        file_logger.log_startup("FileSinkCheck");
    }
    {
        std::ifstream ifs(temp_log);
        FV_ASSERT(ifs.is_open());
        std::ostringstream oss;
        oss << ifs.rdbuf();
        FV_ASSERT(oss.str().find("FileSinkCheck") != std::string::npos);
    }
    std::remove(temp_log.c_str());

    return 0;
}
