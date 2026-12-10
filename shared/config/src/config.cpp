#include "firevision/config/config.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <limits>
#include <sstream>

namespace firevision::config {

namespace {

std::string trim(const std::string& s) {
    const auto first = std::find_if_not(s.begin(), s.end(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    });
    if (first == s.end()) {
        return {};
    }
    const auto last = std::find_if_not(s.rbegin(), s.rend(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    }).base();
    return std::string(first, last);
}

core::Result<std::uint32_t> parse_uint32_strict(const std::string& raw) {
    if (raw.empty()) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed, "Empty integer");
    }
    for (char ch : raw) {
        if (std::isdigit(static_cast<unsigned char>(ch)) == 0) {
            return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                         "Invalid unsigned integer: " + raw);
        }
    }
    try {
        const unsigned long parsed = std::stoul(raw);
        if (parsed > std::numeric_limits<std::uint32_t>::max()) {
            return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                         "Integer overflow: " + raw);
        }
        return static_cast<std::uint32_t>(parsed);
    } catch (...) {
        return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                     "Failed to parse integer: " + raw);
    }
}

core::Result<bool> parse_bool_strict(const std::string& raw) {
    if (raw == "true" || raw == "1") {
        return true;
    }
    if (raw == "false" || raw == "0") {
        return false;
    }
    return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                 "Invalid boolean value: " + raw);
}

std::string strip_quotes(const std::string& s) {
    if (s.size() >= 2U && ((s.front() == '"' && s.back() == '"') ||
                           (s.front() == '\'' && s.back() == '\''))) {
        return s.substr(1U, s.size() - 2U);
    }
    return s;
}

} // namespace

void ConfigSchema::add_rule(SchemaRule rule) {
    rules_.push_back(std::move(rule));
}

const std::vector<SchemaRule>& ConfigSchema::rules() const noexcept {
    return rules_;
}

ConfigSchema ConfigSchema::default_service_schema() {
    ConfigSchema schema;
    schema.add_rule(SchemaRule{"environment", ValueType::String, true, 0U, 0U,
                               {"development", "validation", "production"}});
    schema.add_rule(SchemaRule{"log_level", ValueType::String, true, 0U, 0U,
                               {"DEBUG", "INFO", "WARN", "ERROR"}});
    schema.add_rule(SchemaRule{"heartbeat_interval_ms", ValueType::UInt32, true, 100U, 60000U, {}});
    schema.add_rule(SchemaRule{"heartbeat_timeout_ms", ValueType::UInt32, true, 300U, 180000U, {}});
    schema.add_rule(SchemaRule{"ipc_namespace", ValueType::String, true, 0U, 0U, {}});
    schema.add_rule(SchemaRule{"log_file_enabled", ValueType::Bool, false, 0U, 0U, {}});
    return schema;
}

void ConfigStore::set(std::string key, std::string value) {
    entries_[std::move(key)] = std::move(value);
}

bool ConfigStore::contains(const std::string& key) const {
    return entries_.find(key) != entries_.end();
}

core::Result<std::string> ConfigStore::get_string(const std::string& key) const {
    const auto it = entries_.find(key);
    if (it == entries_.end()) {
        return core::Status::failure(core::ErrorCode::NotFound, "Missing config key: " + key);
    }
    return it->second;
}

core::Result<std::uint32_t> ConfigStore::get_uint32(const std::string& key) const {
    const auto str_res = get_string(key);
    if (!str_res.ok()) {
        return str_res.status();
    }
    return parse_uint32_strict(str_res.value());
}

core::Result<bool> ConfigStore::get_bool(const std::string& key) const {
    const auto str_res = get_string(key);
    if (!str_res.ok()) {
        return str_res.status();
    }
    return parse_bool_strict(str_res.value());
}

const std::map<std::string, std::string>& ConfigStore::entries() const noexcept {
    return entries_;
}

core::Result<ConfigStore> ConfigLoader::load_file(const std::string& path) {
    return load_path(std::filesystem::path(path));
}

core::Result<ConfigStore> ConfigLoader::load_path(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return core::Status::failure(core::ErrorCode::ConfigLoadFailed,
                                     ConfigLocator::format_open_failure(path));
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    const std::string content = trim(buffer.str());
    if (content.empty()) {
        return core::Status::failure(core::ErrorCode::ConfigLoadFailed,
                                     "Config file is empty: " + path.generic_string());
    }
    if (content.front() == '{') {
        return parse_flat_json(content);
    }
    return parse_key_value(content);
}

core::Result<ConfigStore> ConfigLoader::load_located(const std::string& filename) {
    const auto located = ConfigLocator::find(filename);
    if (!located.ok()) {
        return located.status();
    }
    return load_path(located.value());
}

core::Result<ConfigStore> ConfigLoader::parse_key_value(const std::string& content) {
    ConfigStore store;
    std::istringstream iss(content);
    std::string line;
    std::size_t line_no = 0U;
    while (std::getline(iss, line)) {
        ++line_no;
        const std::string cleaned = trim(line);
        if (cleaned.empty() || cleaned.front() == '#') {
            continue;
        }
        const std::size_t eq_pos = cleaned.find('=');
        if (eq_pos == std::string::npos || eq_pos == 0U) {
            return core::Status::failure(core::ErrorCode::ConfigLoadFailed,
                                         "Malformed config line " + std::to_string(line_no));
        }
        const std::string key = trim(cleaned.substr(0U, eq_pos));
        const std::string val = strip_quotes(trim(cleaned.substr(eq_pos + 1U)));
        if (key.empty() || val.empty()) {
            return core::Status::failure(core::ErrorCode::ConfigLoadFailed,
                                         "Empty key or value on line " + std::to_string(line_no));
        }
        store.set(key, val);
    }
    return store;
}

core::Result<ConfigStore> ConfigLoader::parse_flat_json(const std::string& content) {
    const std::string trimmed = trim(content);
    if (trimmed.size() < 2U || trimmed.front() != '{' || trimmed.back() != '}') {
        return core::Status::failure(core::ErrorCode::ConfigLoadFailed,
                                     "Invalid flat JSON object");
    }
    ConfigStore store;
    const std::string body = trimmed.substr(1U, trimmed.size() - 2U);
    std::istringstream iss(body);
    std::string item;
    while (std::getline(iss, item, ',')) {
        const std::string entry = trim(item);
        if (entry.empty()) {
            continue;
        }
        const std::size_t colon = entry.find(':');
        if (colon == std::string::npos) {
            return core::Status::failure(core::ErrorCode::ConfigLoadFailed,
                                         "Malformed JSON entry: " + entry);
        }
        const std::string key = strip_quotes(trim(entry.substr(0U, colon)));
        const std::string val = strip_quotes(trim(entry.substr(colon + 1U)));
        if (key.empty() || val.empty()) {
            return core::Status::failure(core::ErrorCode::ConfigLoadFailed,
                                         "Empty JSON key or value");
        }
        store.set(key, val);
    }
    return store;
}

core::Status ConfigLoader::validate(const ConfigStore& store, const ConfigSchema& schema) {
    for (const auto& rule : schema.rules()) {
        const auto val_res = store.get_string(rule.key);
        if (!val_res.ok()) {
            if (rule.required) {
                return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                             "Missing required key: " + rule.key);
            }
            continue;
        }
        const std::string& raw = val_res.value();
        if (rule.type == ValueType::UInt32) {
            const auto num_res = parse_uint32_strict(raw);
            if (!num_res.ok()) {
                return num_res.status();
            }
            if (rule.max_uint > 0U &&
                (num_res.value() < rule.min_uint || num_res.value() > rule.max_uint)) {
                return core::Status::failure(
                    core::ErrorCode::ConfigValidationFailed,
                    "Key '" + rule.key + "' out of range [" + std::to_string(rule.min_uint) +
                        ", " + std::to_string(rule.max_uint) + "]");
            }
        } else if (rule.type == ValueType::Bool) {
            const auto bool_res = parse_bool_strict(raw);
            if (!bool_res.ok()) {
                return bool_res.status();
            }
        }

        if (!rule.allowed_values.empty()) {
            const auto it = std::find(rule.allowed_values.begin(), rule.allowed_values.end(), raw);
            if (it == rule.allowed_values.end()) {
                return core::Status::failure(core::ErrorCode::ConfigValidationFailed,
                                             "Key '" + rule.key + "' has disallowed value: " + raw);
            }
        }
    }
    return core::Status::success();
}

} // namespace firevision::config
