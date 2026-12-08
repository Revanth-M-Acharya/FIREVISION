#ifndef FIREVISION_QNX_CONFIGURATION_SERVICE_HPP
#define FIREVISION_QNX_CONFIGURATION_SERVICE_HPP

#include <string>

#include "firevision/ipc/service_runner.hpp"

namespace firevision::services {

class ConfigurationService final : public ipc::ManagedService {
public:
    ConfigurationService();

    [[nodiscard]] core::Result<std::string> get_setting(const std::string& key) const;
    [[nodiscard]] bool is_validated() const noexcept;

protected:
    [[nodiscard]] core::Status on_configure(const config::ConfigStore& store) override;
    void on_shutdown() noexcept override;

private:
    bool validated_{false};
};

} // namespace firevision::services

#endif // FIREVISION_QNX_CONFIGURATION_SERVICE_HPP
