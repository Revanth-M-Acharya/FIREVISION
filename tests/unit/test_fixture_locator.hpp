#ifndef FIREVISION_TESTS_TEST_FIXTURE_LOCATOR_HPP
#define FIREVISION_TESTS_TEST_FIXTURE_LOCATOR_HPP

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "firevision/config/config_locator.hpp"

#if defined(__has_include)
#if __has_include("firevision/tests/generated_default_fixtures.hpp")
#define FIREVISION_HAS_GENERATED_FIXTURES 1
#include "firevision/tests/generated_default_fixtures.hpp"
#endif
#endif

namespace firevision::tests {

namespace detail {

inline void append_unique_candidate(std::vector<std::filesystem::path>& out,
                                    const std::filesystem::path& candidate) {
    if (candidate.empty()) {
        return;
    }
    const std::string key = candidate.generic_string();
    for (const auto& existing : out) {
        if (existing.generic_string() == key) {
            return;
        }
    }
    out.push_back(candidate);
}

#ifdef FIREVISION_HAS_GENERATED_FIXTURES
inline bool materialize_fixture_atomic(const std::filesystem::path& target,
                                       const unsigned char* data,
                                       std::size_t size) {
    if (firevision::config::ConfigLocator::is_readable_file(target)) {
        return true;
    }
    std::error_code ec;
    const std::filesystem::path parent = target.parent_path();
    if (!parent.empty()) {
        (void)std::filesystem::create_directories(parent, ec);
    }
    static std::atomic<std::uint64_t> tmp_seq{0U};
    const std::uint64_t seq = tmp_seq.fetch_add(1U, std::memory_order_relaxed);
    std::filesystem::path tmp = target;
    tmp += ".tmp." + std::to_string(seq);
    {
        std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            return false;
        }
        std::string payload;
        payload.reserve(size);
        for (std::size_t i = 0U; i < size; ++i) {
            payload.push_back(static_cast<char>(data[i]));
        }
        ofs.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        ofs.flush();
        if (!ofs.good()) {
            ofs.close();
            (void)std::filesystem::remove(tmp, ec);
            return false;
        }
    }
    std::filesystem::rename(tmp, target, ec);
    if (ec) {
        (void)std::filesystem::remove(tmp, ec);
        return firevision::config::ConfigLocator::is_readable_file(target);
    }
    return firevision::config::ConfigLocator::is_readable_file(target);
}
#endif

} // namespace detail

[[nodiscard]] inline std::string locate_fixture(const std::string& filename) {
    using firevision::config::ConfigLocator;

    std::vector<std::filesystem::path> candidates;
    if (const char* env_dir = std::getenv("FIREVISION_FIXTURES_DIR");
        env_dir != nullptr && env_dir[0] != '\0') {
        detail::append_unique_candidate(candidates, std::filesystem::path(env_dir) / filename);
        detail::append_unique_candidate(candidates,
                                        std::filesystem::path(env_dir) / "tests" / "fixtures" / filename);
    }

    const std::filesystem::path cwd = ConfigLocator::current_working_directory();
    if (!cwd.empty()) {
        detail::append_unique_candidate(candidates, cwd / "tests" / "fixtures" / filename);
        detail::append_unique_candidate(candidates, cwd / "fixtures" / filename);
        detail::append_unique_candidate(candidates, cwd / filename);
    }
    detail::append_unique_candidate(candidates,
                                    std::filesystem::path(".") / "tests" / "fixtures" / filename);
    detail::append_unique_candidate(candidates, std::filesystem::path("..") / "fixtures" / filename);
    detail::append_unique_candidate(candidates,
                                    std::filesystem::path("..") / "tests" / "fixtures" / filename);
    detail::append_unique_candidate(
        candidates, std::filesystem::path("..") / ".." / "tests" / "fixtures" / filename);

    const std::filesystem::path exe_dir = ConfigLocator::executable_directory();
    if (!exe_dir.empty()) {
        detail::append_unique_candidate(candidates, exe_dir / filename);
        detail::append_unique_candidate(candidates, exe_dir / "fixtures" / filename);
        detail::append_unique_candidate(candidates, exe_dir / "tests" / "fixtures" / filename);
        detail::append_unique_candidate(candidates,
                                        (exe_dir / ".." / "fixtures" / filename).lexically_normal());
        detail::append_unique_candidate(
            candidates, (exe_dir / ".." / ".." / "tests" / "fixtures" / filename).lexically_normal());
        detail::append_unique_candidate(
            candidates,
            (exe_dir / ".." / ".." / ".." / "tests" / "fixtures" / filename).lexically_normal());
        detail::append_unique_candidate(
            candidates,
            (exe_dir / ".." / ".." / ".." / ".." / "tests" / "fixtures" / filename).lexically_normal());
        detail::append_unique_candidate(
            candidates,
            (exe_dir / ".." / "share" / "firevision" / "tests" / "fixtures" / filename)
                .lexically_normal());
    }

    detail::append_unique_candidate(candidates,
                                    std::filesystem::path("/tmp/firevision") / filename);
    detail::append_unique_candidate(
        candidates, std::filesystem::path("/tmp/firevision/tests/fixtures") / filename);
    detail::append_unique_candidate(
        candidates, std::filesystem::path("/etc/firevision/fixtures") / filename);
    detail::append_unique_candidate(
        candidates, std::filesystem::path("/opt/firevision/share/firevision/tests/fixtures") / filename);
    detail::append_unique_candidate(
        candidates, std::filesystem::path("/usr/local/share/firevision/tests/fixtures") / filename);

    for (const auto& candidate : candidates) {
        if (ConfigLocator::is_readable_file(candidate)) {
            return candidate.string();
        }
    }

#ifdef FIREVISION_HAS_GENERATED_FIXTURES
    if (filename == "synthetic_building_v1.json") {
        std::vector<std::filesystem::path> cache_targets;
        std::error_code ec;
        const std::filesystem::path sys_tmp = std::filesystem::temp_directory_path(ec);
        if (!ec && !sys_tmp.empty()) {
            detail::append_unique_candidate(cache_targets, sys_tmp / "firevision" / "fixtures" / filename);
        }
        detail::append_unique_candidate(
            cache_targets, std::filesystem::path("/tmp/firevision/fixtures") / filename);
        if (!exe_dir.empty()) {
            detail::append_unique_candidate(cache_targets, exe_dir / "fixtures" / filename);
        }
        if (!cwd.empty()) {
            detail::append_unique_candidate(cache_targets, cwd / "fixtures" / filename);
        }
        for (const auto& cache_path : cache_targets) {
            detail::append_unique_candidate(candidates, cache_path);
            if (detail::materialize_fixture_atomic(
                    cache_path, detail::kGeneratedSyntheticBuildingJsonBytes,
                    detail::kGeneratedSyntheticBuildingJsonSize)) {
                return cache_path.string();
            }
        }
    }
#endif

    std::ostringstream msg;
    msg << "Unable to locate test fixture '" << filename << "'\nAttempted:\n";
    for (const auto& p : candidates) {
        msg << "  - " << p.generic_string() << '\n';
    }
    msg << "cwd=" << cwd.generic_string() << ", exe_dir=" << exe_dir.generic_string();
    throw std::runtime_error(msg.str());
}

} // namespace firevision::tests

#endif // FIREVISION_TESTS_TEST_FIXTURE_LOCATOR_HPP
