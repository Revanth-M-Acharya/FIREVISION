#include "firevision/config/config_locator.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <sstream>
#include <utility>

#if defined(__has_include)
#if __has_include("firevision/config/generated_default_config.hpp")
#define FIREVISION_HAS_GENERATED_DEFAULT_CONFIG 1
#include "firevision/config/generated_default_config.hpp"
#endif
#endif

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace firevision::config {

namespace {

std::mutex& hint_mutex() {
    static std::mutex m;
    return m;
}

std::filesystem::path& stored_exe_dir_hint() {
    static std::filesystem::path dir;
    return dir;
}

std::string read_env_string(const char* name) {
    if (name == nullptr) {
        return {};
    }
    const char* raw = std::getenv(name);
    if (raw == nullptr) {
        return {};
    }
    return std::string(raw);
}

bool contains_case_insensitive(const std::string& haystack, const std::string& needle) {
    if (needle.empty() || haystack.size() < needle.size()) {
        return false;
    }
    const auto it = std::search(
        haystack.begin(), haystack.end(), needle.begin(), needle.end(),
        [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) ==
                   std::tolower(static_cast<unsigned char>(b));
        });
    return it != haystack.end();
}

void append_unique_path(std::vector<std::filesystem::path>& out, const std::filesystem::path& candidate) {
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

void append_env_candidate(std::vector<std::filesystem::path>& out,
                          const std::string& env_val,
                          const std::string& filename) {
    if (env_val.empty()) {
        return;
    }
    const std::filesystem::path env_path(env_val);
    std::error_code ec;
    if (std::filesystem::is_directory(env_path, ec)) {
        append_unique_path(out, env_path / filename);
        return;
    }
    append_unique_path(out, env_path);
}

std::filesystem::path sanitized_install_sysconf_dir(const std::string& filename) {
    std::string prefix_str = "/opt/firevision";
#ifdef FIREVISION_INSTALL_PREFIX
    const std::filesystem::path configured_prefix(FIREVISION_INSTALL_PREFIX);
    if (!configured_prefix.empty() && !ConfigLocator::is_host_specific_path(configured_prefix)) {
        prefix_str = configured_prefix.generic_string();
    }
#endif
    std::string sysconfdir = "etc";
#ifdef FIREVISION_INSTALL_SYSCONFDIR
    const std::filesystem::path configured_sysconf(FIREVISION_INSTALL_SYSCONFDIR);
    if (!configured_sysconf.empty() && !ConfigLocator::is_host_specific_path(configured_sysconf)) {
        sysconfdir = configured_sysconf.generic_string();
    }
#endif
    const std::filesystem::path base(prefix_str);
    const std::filesystem::path conf_rel(sysconfdir);
    if (conf_rel.is_absolute()) {
        return conf_rel / "firevision" / filename;
    }
    return base / conf_rel / "firevision" / filename;
}

std::filesystem::path detect_os_executable_path() {
    std::error_code ec;
#if defined(__QNXNTO__)
    std::ifstream proc_exe("/proc/self/exefile", std::ios::binary);
    if (proc_exe.is_open()) {
        std::string raw;
        std::getline(proc_exe, raw, '\0');
        while (!raw.empty() && (raw.back() == '\n' || raw.back() == '\r' || raw.back() == '\0')) {
            raw.pop_back();
        }
        if (!raw.empty()) {
            return std::filesystem::path(raw);
        }
    }
#elif defined(__APPLE__)
    std::uint32_t size = 0U;
    (void)::_NSGetExecutablePath(nullptr, &size);
    if (size > 0U) {
        std::vector<char> buf(size, '\0');
        if (::_NSGetExecutablePath(buf.data(), &size) == 0) {
            const std::filesystem::path p(buf.data());
            const std::filesystem::path canon = std::filesystem::weakly_canonical(p, ec);
            return ec ? p : canon;
        }
    }
#elif defined(__linux__)
    const std::filesystem::path proc_link = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (!ec && !proc_link.empty()) {
        return proc_link;
    }
#elif defined(_WIN32)
    std::vector<char> buf(4096U, '\0');
    const DWORD len = ::GetModuleFileNameA(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (len > 0U && len < buf.size()) {
        return std::filesystem::path(std::string(buf.data(), len));
    }
#endif
    (void)ec;
    return {};
}

ConfigSearchResult build_base_context() {
    ConfigSearchResult res;
    res.current_working_directory = ConfigLocator::current_working_directory();
    res.executable_directory = ConfigLocator::executable_directory();
    res.primary_env_value = read_env_string(ConfigLocator::kConfigEnvVar);
    res.secondary_env_value = read_env_string(ConfigLocator::kLegacyConfigEnvVar);
    res.target_os = ConfigLocator::target_os_description();
    res.host_os = ConfigLocator::host_os_description();
    return res;
}

} // namespace

std::string ConfigSearchResult::format_diagnostics(const std::string& headline) const {
    std::ostringstream oss;
    oss << headline << '\n';
    oss << "Attempted:\n";
    if (attempted_paths.empty()) {
        oss << "  (none)\n";
    } else {
        for (const auto& candidate : attempted_paths) {
            oss << "  - " << candidate.generic_string() << '\n';
        }
    }
    oss << "Current working directory: "
        << (current_working_directory.empty() ? std::string("(unavailable)")
                                              : current_working_directory.generic_string())
        << '\n';
    oss << "Executable directory: "
        << (executable_directory.empty() ? std::string("(unavailable)")
                                         : executable_directory.generic_string())
        << '\n';
    oss << "Environment variable: " << primary_env_var << '='
        << (primary_env_value.empty() ? std::string("(unset)") : primary_env_value);
    if (!secondary_env_value.empty()) {
        oss << ", " << secondary_env_var << '=' << secondary_env_value;
    }
    oss << '\n';
    oss << "QNX target OS: " << target_os << '\n';
    oss << "Host OS: " << host_os;
    return oss.str();
}

void ConfigLocator::set_executable_hint(const std::string& argv0) {
    if (argv0.empty()) {
        return;
    }
    const std::filesystem::path p(argv0);
    if (!p.has_parent_path() && !p.is_absolute()) {
        return;
    }
    std::error_code ec;
    std::filesystem::path resolved = p;
    if (resolved.is_relative()) {
        resolved = std::filesystem::absolute(resolved, ec);
        if (ec) {
            return;
        }
    }
    const std::filesystem::path parent = resolved.parent_path().lexically_normal();
    if (parent.empty()) {
        return;
    }
    std::lock_guard<std::mutex> lock(hint_mutex());
    stored_exe_dir_hint() = parent;
}

std::filesystem::path ConfigLocator::executable_directory() {
    const std::filesystem::path os_exe = detect_os_executable_path();
    if (!os_exe.empty() && os_exe.has_parent_path()) {
        return os_exe.parent_path().lexically_normal();
    }
    std::lock_guard<std::mutex> lock(hint_mutex());
    return stored_exe_dir_hint();
}

std::filesystem::path ConfigLocator::current_working_directory() {
    std::error_code ec;
    const std::filesystem::path cwd = std::filesystem::current_path(ec);
    if (ec) {
        return {};
    }
    return cwd.lexically_normal();
}

bool ConfigLocator::exists(const std::filesystem::path& path) noexcept {
    if (path.empty()) {
        return false;
    }
    std::error_code ec;
    const std::filesystem::file_status st = std::filesystem::status(path, ec);
    if (ec) {
        return false;
    }
    return std::filesystem::exists(st) && !std::filesystem::is_directory(st);
}

bool ConfigLocator::is_readable_file(const std::filesystem::path& path) noexcept {
    if (!exists(path)) {
        return false;
    }
    std::ifstream probe(path);
    return probe.is_open();
}

std::vector<std::filesystem::path> ConfigLocator::defaultSearchPaths(const std::string& filename) {
    const std::string effective_name = filename.empty() ? std::string(kDefaultConfigFileName) : filename;
    std::vector<std::filesystem::path> paths;

    // a) FIREVISION_CONFIG environment variable (plus legacy FIREVISION_CONFIG_PATH for Momentics)
    append_env_candidate(paths, read_env_string(kConfigEnvVar), effective_name);
    append_env_candidate(paths, read_env_string(kLegacyConfigEnvVar), effective_name);

    // b) Current working directory/config/
    const std::filesystem::path cwd = current_working_directory();
    if (!cwd.empty()) {
        append_unique_path(paths, cwd / "config" / effective_name);
    }

    // c) ./config/
    append_unique_path(paths, std::filesystem::path(".") / "config" / effective_name);

    // d) ../config/
    append_unique_path(paths, std::filesystem::path("..") / "config" / effective_name);

    // e) /etc/firevision/
    append_unique_path(paths, std::filesystem::path("/etc/firevision") / effective_name);

    // f) ${CMAKE_INSTALL_PREFIX}/etc/firevision/ (sanitized prefix + relocatable exe_dir/../etc)
    append_unique_path(paths, sanitized_install_sysconf_dir(effective_name));

    const std::filesystem::path exe_dir = executable_directory();
    if (!exe_dir.empty()) {
        const std::filesystem::path reloc_etc =
            (exe_dir / ".." / "etc" / "firevision" / effective_name).lexically_normal();
        append_unique_path(paths, reloc_etc);

        // g) executable_directory/config/
        append_unique_path(paths, exe_dir / "config" / effective_name);

        // Deployment / QNX target / build-tree fallbacks
        append_unique_path(paths, exe_dir / effective_name);
        append_unique_path(paths, (exe_dir / ".." / "config" / effective_name).lexically_normal());
        append_unique_path(paths, (exe_dir / ".." / ".." / "config" / effective_name).lexically_normal());
        append_unique_path(paths, (exe_dir / ".." / ".." / ".." / "config" / effective_name).lexically_normal());
        append_unique_path(
            paths, (exe_dir / ".." / ".." / ".." / ".." / "config" / effective_name).lexically_normal());
    }

    if (!cwd.empty()) {
        append_unique_path(paths, cwd / effective_name);
        append_unique_path(paths, (cwd / ".." / "etc" / "firevision" / effective_name).lexically_normal());
    }

    append_unique_path(paths, std::filesystem::path("/tmp/firevision") / effective_name);
    append_unique_path(paths, std::filesystem::path("/tmp/firevision/config") / effective_name);
    append_unique_path(paths, std::filesystem::path("/usr/local/etc/firevision") / effective_name);
    append_unique_path(paths, std::filesystem::path("/data/firevision/config") / effective_name);

    std::error_code tmp_ec;
    const std::filesystem::path sys_tmp = std::filesystem::temp_directory_path(tmp_ec);
    if (!tmp_ec && !sys_tmp.empty()) {
        append_unique_path(paths, sys_tmp / "firevision" / effective_name);
    }

    return paths;
}

namespace {

#ifdef FIREVISION_HAS_GENERATED_DEFAULT_CONFIG
bool materialize_default_config(const std::filesystem::path& target) {
    if (ConfigLocator::is_readable_file(target)) {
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
        payload.reserve(detail::kGeneratedDefaultConfigSize);
        for (std::size_t i = 0U; i < detail::kGeneratedDefaultConfigSize; ++i) {
            payload.push_back(static_cast<char>(detail::kGeneratedDefaultConfigBytes[i]));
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
        return ConfigLocator::is_readable_file(target);
    }
    return ConfigLocator::is_readable_file(target);
}
#endif

} // namespace

ConfigSearchResult ConfigLocator::locate(const std::string& filename) {
    ConfigSearchResult res = build_base_context();
    const std::string effective_name = filename.empty() ? std::string(kDefaultConfigFileName) : filename;
    const std::vector<std::filesystem::path> candidates = defaultSearchPaths(effective_name);

    for (const auto& candidate : candidates) {
        res.attempted_paths.push_back(candidate);
        if (is_readable_file(candidate)) {
            res.found = true;
            res.resolved_path = candidate;
            return res;
        }
    }

#ifdef FIREVISION_HAS_GENERATED_DEFAULT_CONFIG
    // Last-resort self-provisioning ONLY for the default development config when no
    // explicit FIREVISION_CONFIG override is set (e.g., standalone /tmp/<exe> QConn runs).
    if (effective_name == kDefaultConfigFileName && res.primary_env_value.empty()) {
        std::vector<std::filesystem::path> cache_targets;
        std::error_code ec;
        const std::filesystem::path sys_tmp = std::filesystem::temp_directory_path(ec);
        if (!ec && !sys_tmp.empty()) {
            append_unique_path(cache_targets, sys_tmp / "firevision" / effective_name);
        }
        append_unique_path(cache_targets, std::filesystem::path("/tmp/firevision") / effective_name);
        if (!res.executable_directory.empty()) {
            append_unique_path(cache_targets, res.executable_directory / "config" / effective_name);
        }
        if (!res.current_working_directory.empty()) {
            append_unique_path(cache_targets, res.current_working_directory / "config" / effective_name);
        }

        for (const auto& cache_path : cache_targets) {
            append_unique_path(res.attempted_paths, cache_path);
            if (materialize_default_config(cache_path)) {
                res.found = true;
                res.resolved_path = cache_path;
                return res;
            }
        }
    }
#endif

    return res;
}

core::Result<std::filesystem::path> ConfigLocator::find(const std::string& filename) {
    const ConfigSearchResult res = locate(filename);
    if (res.found) {
        return res.resolved_path;
    }
    const std::string effective_name = filename.empty() ? std::string(kDefaultConfigFileName) : filename;
    return core::Status::failure(
        core::ErrorCode::ConfigLoadFailed,
        res.format_diagnostics("Unable to open config file: " + effective_name));
}

std::string ConfigLocator::format_open_failure(const std::filesystem::path& requested_path) {
    ConfigSearchResult res = build_base_context();
    if (!requested_path.empty()) {
        res.attempted_paths.push_back(requested_path);
    }
    const std::string name_label = requested_path.filename().empty()
                                       ? std::string(kDefaultConfigFileName)
                                       : requested_path.filename().generic_string();
    for (const auto& fallback : defaultSearchPaths(name_label)) {
        append_unique_path(res.attempted_paths, fallback);
    }
    const std::string path_str =
        requested_path.empty() ? std::string("(empty)") : requested_path.generic_string();
    return res.format_diagnostics("Unable to open config file: " + path_str);
}

bool ConfigLocator::is_host_specific_path(const std::filesystem::path& path) noexcept {
    const std::string raw = path.generic_string();
    if (raw.empty()) {
        return false;
    }
    // Reject Windows drive-letter paths (e.g. C:/..., D:\...)
    if (raw.size() >= 2U && std::isalpha(static_cast<unsigned char>(raw[0])) != 0 && raw[1] == ':') {
        return true;
    }
    if (raw.rfind("/Users/", 0U) == 0U || raw.rfind("/home/", 0U) == 0U) {
        return true;
    }
    if (contains_case_insensitive(raw, "OneDrive") || contains_case_insensitive(raw, "Desktop")) {
        return true;
    }
    return false;
}

std::string ConfigLocator::target_os_description() noexcept {
#if defined(__QNXNTO__)
    return "Yes (QNX Neutrino)";
#else
    return "No";
#endif
}

std::string ConfigLocator::host_os_description() noexcept {
#ifdef FIREVISION_BUILD_HOST_OS
    return FIREVISION_BUILD_HOST_OS;
#elif defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "macOS";
#elif defined(__linux__)
    return "Linux";
#elif defined(__QNXNTO__)
    return "QNX";
#else
    return "Unknown";
#endif
}

} // namespace firevision::config
