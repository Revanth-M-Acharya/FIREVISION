#ifndef FIREVISION_BUILDING_STATE_JSON_READER_HPP
#define FIREVISION_BUILDING_STATE_JSON_READER_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <variant>
#include <vector>

#include "firevision/core/status.hpp"

namespace firevision::building_state::detail {

inline constexpr std::size_t kMaxJsonDepth = 32U;
inline constexpr std::size_t kMaxJsonBytes = 16U * 1024U * 1024U;

struct JsonValue;
using JsonArray = std::vector<JsonValue>;
using JsonObject = std::map<std::string, JsonValue>;

struct JsonValue {
    using Storage = std::variant<std::nullptr_t, bool, double, std::string, JsonArray, JsonObject>;
    Storage data{nullptr};

    [[nodiscard]] bool is_null() const noexcept { return std::holds_alternative<std::nullptr_t>(data); }
    [[nodiscard]] bool is_bool() const noexcept { return std::holds_alternative<bool>(data); }
    [[nodiscard]] bool is_number() const noexcept { return std::holds_alternative<double>(data); }
    [[nodiscard]] bool is_string() const noexcept { return std::holds_alternative<std::string>(data); }
    [[nodiscard]] bool is_array() const noexcept { return std::holds_alternative<JsonArray>(data); }
    [[nodiscard]] bool is_object() const noexcept { return std::holds_alternative<JsonObject>(data); }

    [[nodiscard]] const JsonObject* as_object() const noexcept {
        return std::get_if<JsonObject>(&data);
    }
    [[nodiscard]] const JsonArray* as_array() const noexcept {
        return std::get_if<JsonArray>(&data);
    }
    [[nodiscard]] const std::string* as_string() const noexcept {
        return std::get_if<std::string>(&data);
    }
    [[nodiscard]] const double* as_number() const noexcept {
        return std::get_if<double>(&data);
    }
    [[nodiscard]] const bool* as_bool() const noexcept {
        return std::get_if<bool>(&data);
    }
};

[[nodiscard]] core::Result<JsonValue> parse_json(const std::string& input);

} // namespace firevision::building_state::detail

#endif // FIREVISION_BUILDING_STATE_JSON_READER_HPP
