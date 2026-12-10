#ifndef FIREVISION_CONFIG_CONFIG_LOCATOR_HPP
#define FIREVISION_CONFIG_CONFIG_LOCATOR_HPP

#include <filesystem>
#include <string>
#include <vector>

#include "firevision/core/status.hpp"

namespace firevision::config {

struct ConfigSearchResult {
    bool found{false};
    std::filesystem::path resolved_path{};
    std::vector<std::filesystem::path> attempted_paths{};
    std::filesystem::path current_working_directory{};
    std::filesystem::path executable_directory{};
    std::string primary_env_var{"FIREVISION_CONFIG"};
    std::string primary_env_value{};
    std::string secondary_env_var{"FIREVISION_CONFIG_PATH"};
    std::string secondary_env_value{};
    std::string target_os{};
    std::string host_os{};

    [[nodiscard]] std::string format_diagnostics(const std::string& headline) const;
};

// Cross-platform configuration locator avoiding hardcoded host paths.
class ConfigLocator {
public:
    static constexpr const char* kDefaultConfigFileName = "development.conf";
    static constexpr const char* kConfigEnvVar = "FIREVISION_CONFIG";
    static constexpr const char* kLegacyConfigEnvVar = "FIREVISION_CONFIG_PATH";

    // Records argv[0] from process entry so executable_directory() has a portable fallback.
    static void set_executable_hint(const std::string& argv0);

    [[nodiscard]] static std::filesystem::path executable_directory();
    [[nodiscard]] static std::filesystem::path current_working_directory();

    [[nodiscard]] static bool exists(const std::filesystem::path& path) noexcept;
    [[nodiscard]] static bool is_readable_file(const std::filesystem::path& path) noexcept;

    [[nodiscard]] static std::vector<std::filesystem::path> defaultSearchPaths(
        const std::string& filename = kDefaultConfigFileName);

    [[nodiscard]] static ConfigSearchResult locate(
        const std::string& filename = kDefaultConfigFileName);

    [[nodiscard]] static core::Result<std::filesystem::path> find(
        const std::string& filename = kDefaultConfigFileName);

    [[nodiscard]] static std::string format_open_failure(
        const std::filesystem::path& requested_path);

    [[nodiscard]] static bool is_host_specific_path(const std::filesystem::path& path) noexcept;
    [[nodiscard]] static std::string target_os_description() noexcept;
    [[nodiscard]] static std::string host_os_description() noexcept;
};

} // namespace firevision::config

#endif // FIREVISION_CONFIG_CONFIG_LOCATOR_HPP
