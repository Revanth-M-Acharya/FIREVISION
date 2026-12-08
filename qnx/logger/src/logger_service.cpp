#include "firevision/services/logger_service.hpp"

namespace firevision::services {

LoggerService::LoggerService() : ipc::ManagedService("LoggerService", "logger") {}

std::uint64_t LoggerService::records_processed() const noexcept {
    return records_processed_;
}

core::Status LoggerService::on_configure(const config::ConfigStore& /*store*/) {
    records_processed_ = 0U;
    return core::Status::success();
}

} // namespace firevision::services
