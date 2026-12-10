#ifndef FIREVISION_CONFIG_CONFIG_HPP
#define FIREVISION_CONFIG_CONFIG_HPP

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "firevision/config/config_locator.hpp"
#include "firevision/core/status.hpp"

namespace firevision::config {

enum class ValueType : std::uint8_t {
    String = 0U,
    UInt32 = 1U,
    Bool = 2U
};

struct SchemaRule {
    std::string key{};
    ValueType type{ValueType::String};
    bool required{true};
    std::uint32_t min_uint{0U};
    std::uint32_t max_uint{0U};
    std::vector<std::string> allowed_values{};
};

class ConfigSchema {
public:
    void add_rule(SchemaRule rule);
    [[nodiscard]] const std::vector<SchemaRule>& rules() const noexcept;
    [[nodiscard]] static ConfigSchema default_service_schema();

private:
    std::vector<SchemaRule> rules_;
};

class ConfigStore {
public:
    void set(std::string key, std::string value);
    [[nodiscard]] bool contains(const std::string& key) const;

    [[nodiscard]] core::Result<std::string> get_string(const std::string& key) const;
    [[nodiscard]] core::Result<std::uint32_t> get_uint32(const std::string& key) const;
    [[nodiscard]] core::Result<bool> get_bool(const std::string& key) const;

    [[nodiscard]] const std::map<std::string, std::string>& entries() const noexcept;

private:
    std::map<std::string, std::string> entries_;
};

class ConfigLoader {
public:
    [[nodiscard]] static core::Result<ConfigStore> load_file(const std::string& path);
    [[nodiscard]] static core::Result<ConfigStore> load_path(const std::filesystem::path& path);
    [[nodiscard]] static core::Result<ConfigStore> load_located(
        const std::string& filename = ConfigLocator::kDefaultConfigFileName);
    [[nodiscard]] static core::Result<ConfigStore> parse_key_value(const std::string& content);
    [[nodiscard]] static core::Result<ConfigStore> parse_flat_json(const std::string& content);
    [[nodiscard]] static core::Status validate(const ConfigStore& store, const ConfigSchema& schema);
};

} // namespace firevision::config

#endif // FIREVISION_CONFIG_CONFIG_HPP
