#ifndef FIREVISION_DIAGNOSTICS_DIAGNOSTICS_HPP
#define FIREVISION_DIAGNOSTICS_DIAGNOSTICS_HPP

#include <cstdint>
#include <string>

#include "firevision/time/time.hpp"

namespace firevision::diagnostics {

enum class ServiceStatus : std::uint8_t {
    Starting = 0U,
    Healthy = 1U,
    Degraded = 2U,
    Recovering = 3U,
    Failed = 4U,
    Stopped = 5U
};

struct VersionInfo {
    std::uint16_t major{0U};
    std::uint16_t minor{1U};
    std::uint16_t patch{0U};
    std::string build_tag{"phase-1.5"};
};

struct RuntimeMetrics {
    std::uint64_t messages_processed{0U};
    std::uint64_t errors_recorded{0U};
    std::uint64_t heartbeats_emitted{0U};
    time::Duration uptime{};
};

struct HealthSnapshot {
    std::string service_name{};
    ServiceStatus status{ServiceStatus::Starting};
    std::int64_t pid{0};
    time::Timestamp captured_at{};
};

struct DiagnosticRecord {
    HealthSnapshot health{};
    VersionInfo version{};
    RuntimeMetrics metrics{};
};

/**
 * @brief Pure diagnostic interface implemented by services to expose status, version, health, and metrics.
 */
class DiagnosticProvider {
public:
    virtual ~DiagnosticProvider() = default;

    [[nodiscard]] virtual ServiceStatus current_status() const noexcept = 0;
    [[nodiscard]] virtual VersionInfo version_info() const = 0;
    [[nodiscard]] virtual HealthSnapshot health_snapshot() const = 0;
    [[nodiscard]] virtual RuntimeMetrics runtime_metrics() const = 0;
    [[nodiscard]] virtual DiagnosticRecord diagnostic_record() const = 0;
};

} // namespace firevision::diagnostics

#endif // FIREVISION_DIAGNOSTICS_DIAGNOSTICS_HPP
