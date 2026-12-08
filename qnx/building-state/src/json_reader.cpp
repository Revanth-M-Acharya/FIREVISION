#include "json_reader.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>

namespace firevision::building_state::detail {

namespace {

class JsonParser {
public:
    explicit JsonParser(const std::string& src) noexcept : src_(src) {}

    core::Result<JsonValue> parse_root() {
        if (src_.size() > kMaxJsonBytes) {
            return error("JSON payload exceeds 16 MiB bound");
        }
        skip_ws();
        auto val = parse_value(0U);
        if (!val.ok()) {
            return val.status();
        }
        skip_ws();
        if (pos_ != src_.size()) {
            return error("Unexpected trailing characters after JSON root");
        }
        return val;
    }

private:
    core::Status error(const std::string& msg) const {
        return core::Status::failure(
            core::ErrorCode::ConfigLoadFailed,
            "JSON parse error at line " + std::to_string(line_) + ", col " +
                std::to_string(col_) + ": " + msg);
    }

    char peek() const noexcept {
        return (pos_ < src_.size()) ? src_[pos_] : '\0';
    }

    char advance() noexcept {
        const char ch = src_[pos_++];
        if (ch == '\n') {
            ++line_;
            col_ = 1U;
        } else {
            ++col_;
        }
        return ch;
    }

    void skip_ws() noexcept {
        while (pos_ < src_.size() &&
               std::isspace(static_cast<unsigned char>(src_[pos_])) != 0) {
            (void)advance();
        }
    }

    core::Result<JsonValue> parse_value(std::size_t depth) {
        if (depth >= kMaxJsonDepth) {
            return error("Maximum JSON nesting depth exceeded");
        }
        skip_ws();
        if (pos_ >= src_.size()) {
            return error("Unexpected end of input");
        }
        const char ch = peek();
        if (ch == '{') {
            return parse_object(depth + 1U);
        }
        if (ch == '[') {
            return parse_array(depth + 1U);
        }
        if (ch == '"') {
            auto s = parse_string();
            if (!s.ok()) {
                return s.status();
            }
            return JsonValue{s.value()};
        }
        if (ch == 't') {
            if (src_.compare(pos_, 4U, "true") == 0) {
                for (int i = 0; i < 4; ++i) {
                    (void)advance();
                }
                return JsonValue{true};
            }
            return error("Invalid literal starting with 't'");
        }
        if (ch == 'f') {
            if (src_.compare(pos_, 5U, "false") == 0) {
                for (int i = 0; i < 5; ++i) {
                    (void)advance();
                }
                return JsonValue{false};
            }
            return error("Invalid literal starting with 'f'");
        }
        if (ch == 'n') {
            if (src_.compare(pos_, 4U, "null") == 0) {
                for (int i = 0; i < 4; ++i) {
                    (void)advance();
                }
                return JsonValue{nullptr};
            }
            return error("Invalid literal starting with 'n'");
        }
        if (ch == '-' || std::isdigit(static_cast<unsigned char>(ch)) != 0) {
            return parse_number();
        }
        return error(std::string("Unexpected character '") + ch + "'");
    }

    core::Result<std::string> parse_string() {
        if (advance() != '"') {
            return error("Expected '\"'");
        }
        std::string out;
        while (pos_ < src_.size()) {
            const char ch = advance();
            if (ch == '"') {
                return out;
            }
            if (static_cast<unsigned char>(ch) < 0x20U) {
                return error("Unescaped control character in string");
            }
            if (ch == '\\') {
                if (pos_ >= src_.size()) {
                    return error("Unterminated escape sequence");
                }
                const char esc = advance();
                switch (esc) {
                    case '"':
                        out.push_back('"');
                        break;
                    case '\\':
                        out.push_back('\\');
                        break;
                    case '/':
                        out.push_back('/');
                        break;
                    case 'b':
                        out.push_back('\b');
                        break;
                    case 'f':
                        out.push_back('\f');
                        break;
                    case 'n':
                        out.push_back('\n');
                        break;
                    case 'r':
                        out.push_back('\r');
                        break;
                    case 't':
                        out.push_back('\t');
                        break;
                    default:
                        return error(std::string("Unsupported escape \\") + esc);
                }
            } else {
                out.push_back(ch);
            }
        }
        return error("Unterminated string literal");
    }

    core::Result<JsonValue> parse_number() {
        const std::size_t start = pos_;
        if (peek() == '-') {
            (void)advance();
        }
        if (pos_ >= src_.size() || std::isdigit(static_cast<unsigned char>(peek())) == 0) {
            return error("Invalid number");
        }
        while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(peek())) != 0) {
            (void)advance();
        }
        if (pos_ < src_.size() && peek() == '.') {
            (void)advance();
            if (pos_ >= src_.size() || std::isdigit(static_cast<unsigned char>(peek())) == 0) {
                return error("Invalid fractional number");
            }
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(peek())) != 0) {
                (void)advance();
            }
        }
        if (pos_ < src_.size() && (peek() == 'e' || peek() == 'E')) {
            (void)advance();
            if (pos_ < src_.size() && (peek() == '+' || peek() == '-')) {
                (void)advance();
            }
            if (pos_ >= src_.size() || std::isdigit(static_cast<unsigned char>(peek())) == 0) {
                return error("Invalid exponent");
            }
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(peek())) != 0) {
                (void)advance();
            }
        }
        const std::string token = src_.substr(start, pos_ - start);
        char* end_ptr = nullptr;
        const double val = std::strtod(token.c_str(), &end_ptr);
        if (end_ptr != token.c_str() + token.size() || !std::isfinite(val)) {
            return error("Number out of finite double range");
        }
        return JsonValue{val};
    }

    core::Result<JsonValue> parse_array(std::size_t depth) {
        (void)advance(); // '['
        JsonArray arr;
        skip_ws();
        if (peek() == ']') {
            (void)advance();
            return JsonValue{std::move(arr)};
        }
        while (true) {
            auto elem = parse_value(depth);
            if (!elem.ok()) {
                return elem.status();
            }
            arr.push_back(std::move(elem.value()));
            skip_ws();
            if (peek() == ']') {
                (void)advance();
                return JsonValue{std::move(arr)};
            }
            if (peek() != ',') {
                return error("Expected ',' or ']' in array");
            }
            (void)advance();
        }
    }

    core::Result<JsonValue> parse_object(std::size_t depth) {
        (void)advance(); // '{'
        JsonObject obj;
        skip_ws();
        if (peek() == '}') {
            (void)advance();
            return JsonValue{std::move(obj)};
        }
        while (true) {
            skip_ws();
            if (peek() != '"') {
                return error("Expected string key in object");
            }
            auto key = parse_string();
            if (!key.ok()) {
                return key.status();
            }
            skip_ws();
            if (peek() != ':') {
                return error("Expected ':' after object key");
            }
            (void)advance();
            auto val = parse_value(depth);
            if (!val.ok()) {
                return val.status();
            }
            obj[key.value()] = std::move(val.value());
            skip_ws();
            if (peek() == '}') {
                (void)advance();
                return JsonValue{std::move(obj)};
            }
            if (peek() != ',') {
                return error("Expected ',' or '}' in object");
            }
            (void)advance();
        }
    }

    const std::string& src_;
    std::size_t pos_{0U};
    std::size_t line_{1U};
    std::size_t col_{1U};
};

} // namespace

core::Result<JsonValue> parse_json(const std::string& input) {
    JsonParser parser(input);
    return parser.parse_root();
}

} // namespace firevision::building_state::detail
