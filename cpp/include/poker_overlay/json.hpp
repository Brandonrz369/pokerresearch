#pragma once

#include <cctype>
#include <cstddef>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace mini_json {

class parse_error : public std::runtime_error {
  public:
    explicit parse_error(const std::string &message) : std::runtime_error(message) {}
};

class value {
  public:
    using object_t = std::map<std::string, value>;
    using array_t = std::vector<value>;
    using storage_t = std::variant<std::nullptr_t, bool, double, std::string, array_t, object_t>;

    value() : data_(nullptr) {}
    value(std::nullptr_t) : data_(nullptr) {}
    value(bool boolean) : data_(boolean) {}
    value(double number) : data_(number) {}
    value(int number) : data_(static_cast<double>(number)) {}
    value(const char *text) : data_(std::string(text)) {}
    value(std::string text) : data_(std::move(text)) {}
    value(array_t array) : data_(std::move(array)) {}
    value(object_t object) : data_(std::move(object)) {}

    bool is_null() const { return std::holds_alternative<std::nullptr_t>(data_); }
    bool is_boolean() const { return std::holds_alternative<bool>(data_); }
    bool is_number() const { return std::holds_alternative<double>(data_); }
    bool is_string() const { return std::holds_alternative<std::string>(data_); }
    bool is_array() const { return std::holds_alternative<array_t>(data_); }
    bool is_object() const { return std::holds_alternative<object_t>(data_); }

    bool as_boolean(bool fallback = false) const {
        return is_boolean() ? std::get<bool>(data_) : fallback;
    }

    double as_number(double fallback = 0.0) const {
        return is_number() ? std::get<double>(data_) : fallback;
    }

    const std::string &as_string(const std::string &fallback = empty_string()) const {
        return is_string() ? std::get<std::string>(data_) : fallback;
    }

    const array_t &as_array() const {
        if (!is_array()) {
            throw parse_error("JSON value is not an array");
        }
        return std::get<array_t>(data_);
    }

    array_t &as_array() {
        if (!is_array()) {
            throw parse_error("JSON value is not an array");
        }
        return std::get<array_t>(data_);
    }

    const object_t &as_object() const {
        if (!is_object()) {
            throw parse_error("JSON value is not an object");
        }
        return std::get<object_t>(data_);
    }

    object_t &as_object() {
        if (!is_object()) {
            throw parse_error("JSON value is not an object");
        }
        return std::get<object_t>(data_);
    }

    const value &at(const std::string &key) const {
        const auto &object = as_object();
        auto it = object.find(key);
        if (it == object.end()) {
            throw parse_error("Missing key: " + key);
        }
        return it->second;
    }

    std::string dump(int indent = 0) const {
        return dump_impl(indent, 0);
    }

  private:
    storage_t data_;

    static const std::string &empty_string() {
        static const std::string empty;
        return empty;
    }

    std::string dump_impl(int indent, int depth) const {
        if (is_null()) {
            return "null";
        }
        if (is_boolean()) {
            return as_boolean() ? "true" : "false";
        }
        if (is_number()) {
            std::string buffer = std::to_string(as_number());
            // Trim trailing zeros for readability.
            while (!buffer.empty() && buffer.back() == '0') {
                buffer.pop_back();
            }
            if (!buffer.empty() && buffer.back() == '.') {
                buffer.pop_back();
            }
            if (buffer.empty()) {
                buffer = "0";
            }
            return buffer;
        }
        if (is_string()) {
            return '"' + escape_string(as_string()) + '"';
        }
        if (is_array()) {
            const auto &array = as_array();
            if (array.empty()) {
                return "[]";
            }
            std::string output = "[";
            bool first = true;
            for (const auto &item : array) {
                if (!first) {
                    output += ",";
                }
                first = false;
                if (indent > 0) {
                    output += "\n" + std::string((depth + 1) * indent, ' ');
                }
                output += item.dump_impl(indent, depth + 1);
            }
            if (indent > 0) {
                output += "\n" + std::string(depth * indent, ' ');
            }
            output += "]";
            return output;
        }
        const auto &object = as_object();
        if (object.empty()) {
            return "{}";
        }
        std::string output = "{";
        bool first = true;
        for (const auto &entry : object) {
            if (!first) {
                output += ",";
            }
            first = false;
            if (indent > 0) {
                output += "\n" + std::string((depth + 1) * indent, ' ');
            }
            output += '"' + escape_string(entry.first) + '"';
            output += ':';
            if (indent > 0) {
                output += ' ';
            }
            output += entry.second.dump_impl(indent, depth + 1);
        }
        if (indent > 0) {
            output += "\n" + std::string(depth * indent, ' ');
        }
        output += "}";
        return output;
    }

    static std::string escape_string(const std::string &input) {
        std::string output;
        output.reserve(input.size());
        for (char ch : input) {
            switch (ch) {
            case '\\':
                output += "\\\\";
                break;
            case '\"':
                output += "\\\"";
                break;
            case '\n':
                output += "\\n";
                break;
            case '\r':
                output += "\\r";
                break;
            case '\t':
                output += "\\t";
                break;
            default:
                output += ch;
                break;
            }
        }
        return output;
    }
};

class parser {
  public:
    explicit parser(std::string_view text) : text_(text) {}

    value parse_value() {
        skip_whitespace();
        if (pos_ >= text_.size()) {
            throw parse_error("Unexpected end of input");
        }
        char ch = text_[pos_];
        if (ch == '"') {
            return parse_string();
        }
        if (ch == '{') {
            return parse_object();
        }
        if (ch == '[') {
            return parse_array();
        }
        if (ch == 't' || ch == 'f') {
            return parse_boolean();
        }
        if (ch == 'n') {
            return parse_null();
        }
        if (ch == '-' || std::isdigit(static_cast<unsigned char>(ch))) {
            return parse_number();
        }
        throw parse_error(std::string("Unexpected character: ") + ch);
    }

    void consume_whitespace() {
        skip_whitespace();
        if (pos_ != text_.size()) {
            throw parse_error("Unexpected trailing content in JSON");
        }
    }

  private:
    std::string_view text_;
    std::size_t pos_ = 0;

    void skip_whitespace() {
        while (pos_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[pos_]))) {
            ++pos_;
        }
    }

    char next_char() {
        if (pos_ >= text_.size()) {
            throw parse_error("Unexpected end of input");
        }
        return text_[pos_++];
    }

    void expect(const std::string &keyword) {
        for (char expected : keyword) {
            if (next_char() != expected) {
                throw parse_error("Invalid token in JSON");
            }
        }
    }

    value parse_string() {
        if (next_char() != '"') {
            throw parse_error("Expected opening quote for string");
        }
        std::string result;
        while (pos_ < text_.size()) {
            char ch = next_char();
            if (ch == '"') {
                return value(std::move(result));
            }
            if (ch == '\\') {
                if (pos_ >= text_.size()) {
                    throw parse_error("Invalid escape sequence");
                }
                char escaped = next_char();
                switch (escaped) {
                case '"':
                    result.push_back('"');
                    break;
                case '\\':
                    result.push_back('\\');
                    break;
                case '/':
                    result.push_back('/');
                    break;
                case 'b':
                    result.push_back('\b');
                    break;
                case 'f':
                    result.push_back('\f');
                    break;
                case 'n':
                    result.push_back('\n');
                    break;
                case 'r':
                    result.push_back('\r');
                    break;
                case 't':
                    result.push_back('\t');
                    break;
                case 'u':
                    result += parse_unicode_escape();
                    break;
                default:
                    throw parse_error("Unknown escape sequence in string");
                }
            } else {
                result.push_back(ch);
            }
        }
        throw parse_error("Unterminated string literal");
    }

    std::string parse_unicode_escape() {
        if (pos_ + 4 > text_.size()) {
            throw parse_error("Incomplete unicode escape");
        }
        std::string hex(text_.substr(pos_, 4));
        pos_ += 4;
        char16_t code_point = 0;
        for (char digit : hex) {
            code_point <<= 4;
            if (digit >= '0' && digit <= '9') {
                code_point += static_cast<char16_t>(digit - '0');
            } else if (digit >= 'a' && digit <= 'f') {
                code_point += static_cast<char16_t>(10 + digit - 'a');
            } else if (digit >= 'A' && digit <= 'F') {
                code_point += static_cast<char16_t>(10 + digit - 'A');
            } else {
                throw parse_error("Invalid unicode escape digit");
            }
        }
        std::string result;
        if (code_point <= 0x7F) {
            result.push_back(static_cast<char>(code_point));
        } else if (code_point <= 0x7FF) {
            result.push_back(static_cast<char>(0xC0 | (code_point >> 6)));
            result.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
        } else {
            result.push_back(static_cast<char>(0xE0 | (code_point >> 12)));
            result.push_back(static_cast<char>(0x80 | ((code_point >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (code_point & 0x3F)));
        }
        return result;
    }

    value parse_number() {
        std::size_t start = pos_;
        if (text_[pos_] == '-') {
            ++pos_;
        }
        while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
            ++pos_;
        }
        if (pos_ < text_.size() && text_[pos_] == '.') {
            ++pos_;
            while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
                ++pos_;
            }
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            ++pos_;
            if (text_[pos_] == '+' || text_[pos_] == '-') {
                ++pos_;
            }
            while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
                ++pos_;
            }
        }
        auto view = text_.substr(start, pos_ - start);
        return value(std::stod(std::string(view)));
    }

    value parse_array() {
        if (next_char() != '[') {
            throw parse_error("Expected '[' to begin array");
        }
        value::array_t array;
        skip_whitespace();
        if (pos_ < text_.size() && text_[pos_] == ']') {
            ++pos_;
            return value(array);
        }
        while (true) {
            array.push_back(parse_value());
            skip_whitespace();
            if (pos_ >= text_.size()) {
                throw parse_error("Unterminated array");
            }
            char ch = text_[pos_++];
            if (ch == ']') {
                break;
            }
            if (ch != ',') {
                throw parse_error("Expected ',' between array elements");
            }
            skip_whitespace();
        }
        return value(array);
    }

    value parse_object() {
        if (next_char() != '{') {
            throw parse_error("Expected '{' to begin object");
        }
        value::object_t object;
        skip_whitespace();
        if (pos_ < text_.size() && text_[pos_] == '}') {
            ++pos_;
            return value(object);
        }
        while (true) {
            skip_whitespace();
            value key = parse_string();
            skip_whitespace();
            if (next_char() != ':') {
                throw parse_error("Expected ':' after object key");
            }
            skip_whitespace();
            object.emplace(key.as_string(), parse_value());
            skip_whitespace();
            if (pos_ >= text_.size()) {
                throw parse_error("Unterminated object");
            }
            char ch = text_[pos_++];
            if (ch == '}') {
                break;
            }
            if (ch != ',') {
                throw parse_error("Expected ',' between object entries");
            }
            skip_whitespace();
        }
        return value(object);
    }

    value parse_boolean() {
        if (text_.substr(pos_, 4) == "true") {
            pos_ += 4;
            return value(true);
        }
        if (text_.substr(pos_, 5) == "false") {
            pos_ += 5;
            return value(false);
        }
        throw parse_error("Invalid boolean literal");
    }

    value parse_null() {
        expect("null");
        return value(nullptr);
    }
};

inline value parse(std::string_view text) {
    parser p(text);
    value root = p.parse_value();
    p.consume_whitespace();
    return root;
}

} // namespace mini_json

