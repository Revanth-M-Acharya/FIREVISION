#ifndef FIREVISION_TESTS_TEST_FIXTURE_LOCATOR_HPP
#define FIREVISION_TESTS_TEST_FIXTURE_LOCATOR_HPP

#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "firevision/config/config_locator.hpp"

namespace firevision::tests {

[[nodiscard]] inline std::string locate_fixture(const std::string& filename) {
    using firevision::config::ConfigLocator;

    std::vector<std::filesystem::path> candidates;
    if (const char* env_dir = std::getenv("FIREVISION_FIXTURES_DIR");
        env_dir != nullptr && env_dir[0] != '\0') {
        candidates.push_back(std::filesystem::path(env_dir) / filename);
    }

    const std::filesystem::path cwd = ConfigLocator::current_working_directory();
    if (!cwd.empty()) {
        candidates.push_back(cwd / "tests" / "fixtures" / filename);
        candidates.push_back(cwd / "fixtures" / filename);
    }
    candidates.push_back(std::filesystem::path(".") / "tests" / "fixtures" / filename);
    candidates.push_back(std::filesystem::path("..") / "fixtures" / filename);
    candidates.push_back(std::filesystem::path("..") / "tests" / "fixtures" / filename);
    candidates.push_back(std::filesystem::path("..") / ".." / "tests" / "fixtures" / filename);

    const std::filesystem::path exe_dir = ConfigLocator::executable_directory();
    if (!exe_dir.empty()) {
        candidates.push_back(exe_dir / filename);
        candidates.push_back(exe_dir / "fixtures" / filename);
        candidates.push_back(exe_dir / "tests" / "fixtures" / filename);
        candidates.push_back((exe_dir / ".." / "fixtures" / filename).lexically_normal());
        candidates.push_back((exe_dir / ".." / ".." / "tests" / "fixtures" / filename).lexically_normal());
        candidates.push_back((exe_dir / ".." / ".." / ".." / "tests" / "fixtures" / filename).lexically_normal());
        candidates.push_back(
            (exe_dir / ".." / ".." / ".." / ".." / "tests" / "fixtures" / filename).lexically_normal());
        candidates.push_back(
            (exe_dir / ".." / "share" / "firevision" / "tests" / "fixtures" / filename).lexically_normal());
    }

    candidates.push_back(std::filesystem::path("/etc/firevision/fixtures") / filename);
    candidates.push_back(std::filesystem::path("/opt/firevision/share/firevision/tests/fixtures") / filename);

    for (const auto& candidate : candidates) {
        if (ConfigLocator::is_readable_file(candidate)) {
            return candidate.string();
        }
    }

    throw std::runtime_error("Unable to locate test fixture '" + filename + "' from cwd='" +
                             cwd.generic_string() + "', exe_dir='" + exe_dir.generic_string() + "'");
}

} // namespace firevision::tests

#endif // FIREVISION_TESTS_TEST_FIXTURE_LOCATOR_HPP
