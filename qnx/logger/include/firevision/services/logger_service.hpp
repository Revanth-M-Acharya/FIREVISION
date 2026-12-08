#ifndef FIREVISION_QNX_LOGGER_SERVICE_HPP
#define FIREVISION_QNX_LOGGER_SERVICE_HPP

#include <cstdint>

#include "firevision/ipc/service_runner.hpp"

namespace firevision::services {

class LoggerService final : public ipc::ManagedService {
public:
    LoggerService();

    [[nodiscard]] std::uint64_t records_processed() const noexcept;

protected:
    [[nodiscard]] core::Status on_configure(const config::ConfigStore& store) override;

private:
    std::uint64_t records_processed_{0U};
};

} // namespace firevision::services

#endif // FIREVISION_QNX_LOGGER_SERVICE_HPP
