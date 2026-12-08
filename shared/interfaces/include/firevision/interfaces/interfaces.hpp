#ifndef FIREVISION_INTERFACES_INTERFACES_HPP
#define FIREVISION_INTERFACES_INTERFACES_HPP

#include <cstddef>
#include <cstdint>
#include <string>

#include "firevision/diagnostics/diagnostics.hpp"
#include "firevision/domain/building_state.hpp"
#include "firevision/domain/ids/ids.hpp"
#include "firevision/time/time.hpp"

namespace firevision::interfaces {

enum class LogSeverity : std::uint8_t {
    Debug = 0U,
    Info = 1U,
    Warn = 2U,
    Error = 3U
};

/**
 * @brief Abstract logging interface.
 */
class ILogger {
public:
    virtual ~ILogger() = default;
    virtual void write(LogSeverity severity,
                       const std::string& event,
                       const std::string& message) = 0;
};

/**
 * @brief Abstract configuration access interface.
 */
class IConfiguration {
public:
    virtual ~IConfiguration() = default;
    [[nodiscard]] virtual bool has_key(const std::string& key) const = 0;
    [[nodiscard]] virtual std::string get_value(const std::string& key,
                                                const std::string& default_value) const = 0;
};

/**
 * @brief Abstract health monitor interface.
 */
class IHealthMonitor {
public:
    virtual ~IHealthMonitor() = default;
    virtual void record_service_heartbeat(const diagnostics::HealthSnapshot& snapshot) = 0;
    [[nodiscard]] virtual diagnostics::ServiceStatus query_service_status(
        const std::string& service_name) const = 0;
};

/**
 * @brief Abstract IPC channel interface.
 */
class IIPCChannel {
public:
    virtual ~IIPCChannel() = default;
    [[nodiscard]] virtual bool open(const std::string& endpoint) = 0;
    virtual void close() noexcept = 0;
    [[nodiscard]] virtual bool is_open() const noexcept = 0;
};

/**
 * @brief Base abstract service interface (all FireVision services implement or wrap this).
 */
class IService : public diagnostics::DiagnosticProvider {
public:
    ~IService() override = default;
    [[nodiscard]] virtual bool start() = 0;
    virtual void stop() noexcept = 0;
    [[nodiscard]] virtual const std::string& service_name() const noexcept = 0;
};

/**
 * @brief Abstract Building State Service contract.
 */
class IBuildingStateService : public IService {
public:
    ~IBuildingStateService() override = default;
    [[nodiscard]] virtual domain::BuildingState current_snapshot() const = 0;
    [[nodiscard]] virtual std::uint64_t state_version() const noexcept = 0;
};

/**
 * @brief Abstract Configuration Service contract.
 */
class IConfigurationService : public IService {
public:
    ~IConfigurationService() override = default;
    [[nodiscard]] virtual const IConfiguration& configuration() const = 0;
    [[nodiscard]] virtual bool is_validated() const noexcept = 0;
};

/**
 * @brief Abstract Logger Service contract.
 */
class ILoggerService : public IService {
public:
    ~ILoggerService() override = default;
    [[nodiscard]] virtual ILogger& logger() noexcept = 0;
};

/**
 * @brief Abstract Health Monitor Service contract.
 */
class IHealthMonitorService : public IService, public IHealthMonitor {
public:
    ~IHealthMonitorService() override = default;
};

/**
 * @brief Abstract IPC Service contract.
 */
class IIPCService : public IService {
public:
    ~IIPCService() override = default;
    [[nodiscard]] virtual bool register_endpoint(const std::string& service_name,
                                                 const std::string& attach_path) = 0;
};

} // namespace firevision::interfaces

#endif // FIREVISION_INTERFACES_INTERFACES_HPP
