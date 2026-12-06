#include "sentinela/json.hpp"

#include <stdexcept>

#include "ascii.hpp"

namespace sentinela::json {
namespace {

constexpr unsigned kHighSurrogateFirst = 0xD800;
constexpr unsigned kHighSurrogateLast = 0xDBFF;
constexpr unsigned kLowSurrogateFirst = 0xDC00;
constexpr unsigned kLowSurrogateLast = 0xDFFF;
constexpr unsigned kFirstControlCharAbove = 0x20;
constexpr int kMaxDepth = 256;

void append_utf8(std::string& out, unsigned code_point) {
    const auto put = [&](unsigned byte) { out.push_back(static_cast<char>(byte)); };
    if (code_point < 0x80) {
        put(code_point);
    } else if (code_point < 0x800) {
        put(0xC0 | (code_point >> 6));
        put(0x80 | (code_point & 0x3F));
    } else if (code_point < 0x10000) {
        put(0xE0 | (code_point >> 12));
        put(0x80 | ((code_point >> 6) & 0x3F));
        put(0x80 | (code_point & 0x3F));
    } else {
        put(0xF0 | (code_point >> 18));
        put(0x80 | ((code_point >> 12) & 0x3F));
        put(0x80 | ((code_point >> 6) & 0x3F));
        put(0x80 | (code_point & 0x3F));
    }
}

std::string_view short_escape(char c) noexcept {
    switch (c) {
        case '"': return "\\\"";
        case '\\': return "\\\\";
        case '\b': return "\\b";
        case '\f': return "\\f";
        case '\n': return "\\n";
        case '\r': return "\\r";
        case '\t': return "\\t";
        default: return {};
    }
}

class Parser {
public:
    explicit Parser(std::string_view text) : text_(text) {}

    std::vector<std::pair<std::string, std::string>> parse_object() {
        std::vector<std::pair<std::string, std::string>> members;
        expect('{');
        if (consume('}')) {
            expect_end();
            return members;
        }
        do {
            std::string key = parse_string();
            expect(':');
            members.emplace_back(std::move(key), parse_string());
        } while (consume(','));
        expect('}');
        expect_end();
        return members;
    }

    Value parse_document() {
        Value value = parse_value(0);
        expect_end();
        return value;
    }

private:
    Value parse_value(int depth) {
        if (depth > kMaxDepth) fail("aninhamento profundo demais");
        skip_whitespace();
        if (pos_ >= text_.size()) fail("valor ausente");
        switch (text_[pos_]) {
            case '{': return parse_object_value(depth);
            case '[': return parse_array(depth);
            case '"': return parse_string();
            case 't': return parse_literal("true", Value(true));
            case 'f': return parse_literal("false", Value(false));
            case 'n': return parse_literal("null", Value(nullptr));
            default: return parse_number();
        }
    }

    Value parse_object_value(int depth) {
        Value::Object members;
        expect('{');
        if (consume('}')) return members;
        do {
            std::string key = parse_string();
            expect(':');
            members.emplace_back(std::move(key), parse_value(depth + 1));
        } while (consume(','));
        expect('}');
        return members;
    }

    Value parse_array(int depth) {
        Value::Array items;
        expect('[');
        if (consume(']')) return items;
        do {
            items.push_back(parse_value(depth + 1));
        } while (consume(','));
        expect(']');
        return items;
    }

    Value parse_literal(std::string_view literal, Value value) {
        if (text_.substr(pos_, literal.size()) != literal) fail("literal inválido");
        pos_ += literal.size();
        return value;
    }

    std::size_t skip_digits() noexcept {
        const std::size_t begin = pos_;
        while (pos_ < text_.size() && ascii::is_digit(text_[pos_])) ++pos_;
        return pos_ - begin;
    }

    // Gramática do RFC 8259: -?(0|[1-9]d*)(.d+)?([eE][+-]?d+)?
    Value parse_number() {
        const std::size_t begin = pos_;
        if (text_[pos_] == '-') ++pos_;
        const bool leading_zero = pos_ < text_.size() && text_[pos_] == '0';
        const std::size_t integer_digits = skip_digits();
        if (integer_digits == 0 || (leading_zero && integer_digits > 1)) fail("número inválido");
        if (pos_ < text_.size() && text_[pos_] == '.') {
            ++pos_;
            if (skip_digits() == 0) fail("número inválido");
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) ++pos_;
            if (skip_digits() == 0) fail("número inválido");
        }
        return Value::Number{std::string(text_.substr(begin, pos_ - begin))};
    }

    [[noreturn]] void fail(const char* reason) const {
        throw std::runtime_error("JSON inválido (posição " + std::to_string(pos_) + "): " + reason);
    }

    void expect_end() {
        skip_whitespace();
        if (pos_ != text_.size()) fail("conteúdo após o fim do documento");
    }

    void skip_whitespace() noexcept {
        while (pos_ < text_.size() && (text_[pos_] == ' ' || text_[pos_] == '\n' || text_[pos_] == '\r' ||
                                       text_[pos_] == '\t')) {
            ++pos_;
        }
    }

    bool consume(char c) noexcept {
        skip_whitespace();
        if (pos_ >= text_.size() || text_[pos_] != c) return false;
        ++pos_;
        return true;
    }

    void expect(char c) {
        if (!consume(c)) fail("caractere inesperado");
    }

    char next_char(const char* reason_if_missing) {
        if (pos_ >= text_.size()) fail(reason_if_missing);
        return text_[pos_++];
    }

    unsigned parse_hex4() {
        unsigned value = 0;
        for (int k = 0; k < 4; ++k) {
            const char c = next_char("escape \\u incompleto");
            value <<= 4;
            if (c >= '0' && c <= '9') {
                value |= static_cast<unsigned>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                value |= static_cast<unsigned>(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                value |= static_cast<unsigned>(c - 'A' + 10);
            } else {
                fail("dígito hexadecimal inválido");
            }
        }
        return value;
    }

    unsigned parse_code_point() {
        const unsigned high = parse_hex4();
        if (high >= kLowSurrogateFirst && high <= kLowSurrogateLast) fail("surrogate baixo sem par");
        if (high < kHighSurrogateFirst || high > kHighSurrogateLast) return high;

        if (text_.substr(pos_, 2) != "\\u") fail("surrogate alto sem par");
        pos_ += 2;
        const unsigned low = parse_hex4();
        if (low < kLowSurrogateFirst || low > kLowSurrogateLast) fail("surrogate baixo inválido");
        return 0x10000 + ((high - kHighSurrogateFirst) << 10) + (low - kLowSurrogateFirst);
    }

    void parse_escape(std::string& out) {
        switch (const char c = next_char("escape incompleto")) {
            case '"':
            case '\\':
            case '/': out.push_back(c); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': append_utf8(out, parse_code_point()); break;
            default: fail("escape inválido");
        }
    }

    std::string parse_string() {
        expect('"');
        std::string out;
        while (true) {
            const char c = next_char("string não terminada");
            if (c == '"') return out;
            if (static_cast<unsigned char>(c) < kFirstControlCharAbove) fail("caractere de controle dentro de string");
            if (c == '\\') {
                parse_escape(out);
            } else {
                out.push_back(c);
            }
        }
    }

    std::string_view text_;
    std::size_t pos_ = 0;
};

}  // namespace

std::string escape(std::string_view s) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(s.size() + 2);
    for (const char c : s) {
        const auto byte = static_cast<unsigned char>(c);
        if (const auto short_form = short_escape(c); !short_form.empty()) {
            out += short_form;
        } else if (byte < kFirstControlCharAbove) {
            out += "\\u00";
            out += kHex[byte >> 4];
            out += kHex[byte & 0x0F];
        } else {
            out += c;
        }
    }
    return out;
}

std::vector<std::pair<std::string, std::string>> parse_string_object(std::string_view text) {
    return Parser(text).parse_object();
}

namespace {

[[noreturn]] void wrong_type(const char* expected) {
    throw std::runtime_error(std::string("JSON: esperado ") + expected);
}

void write(std::string& out, const Value& value);

struct Writer {
    std::string& out;

    void operator()(std::nullptr_t) const { out += "null"; }
    void operator()(bool b) const { out += b ? "true" : "false"; }
    void operator()(const Value::Number& n) const { out += n.text; }
    void operator()(const std::string& s) const {
        out += '"';
        out += escape(s);
        out += '"';
    }
    void operator()(const Value::Array& items) const {
        out += '[';
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (i > 0) out += ',';
            write(out, items[i]);
        }
        out += ']';
    }
    void operator()(const Value::Object& members) const {
        out += '{';
        for (std::size_t i = 0; i < members.size(); ++i) {
            if (i > 0) out += ',';
            (*this)(members[i].first);
            out += ':';
            write(out, members[i].second);
        }
        out += '}';
    }
};

}  // namespace

bool Value::is_true() const noexcept {
    const bool* b = std::get_if<bool>(&data_);
    return b != nullptr && *b;
}

std::string& Value::as_string() {
    if (!is_string()) wrong_type("string");
    return std::get<std::string>(data_);
}

const std::string& Value::as_string() const {
    if (!is_string()) wrong_type("string");
    return std::get<std::string>(data_);
}

Value::Array& Value::as_array() {
    if (!is_array()) wrong_type("array");
    return std::get<Array>(data_);
}

const Value::Array& Value::as_array() const {
    if (!is_array()) wrong_type("array");
    return std::get<Array>(data_);
}

Value::Object& Value::as_object() {
    if (!is_object()) wrong_type("objeto");
    return std::get<Object>(data_);
}

const Value::Object& Value::as_object() const {
    if (!is_object()) wrong_type("objeto");
    return std::get<Object>(data_);
}

Value* Value::find(std::string_view key) & noexcept {
    auto* members = std::get_if<Object>(&data_);
    if (members == nullptr) return nullptr;
    for (auto& [name, value] : *members) {
        if (name == key) return &value;
    }
    return nullptr;
}

const Value* Value::find(std::string_view key) const& noexcept { return const_cast<Value*>(this)->find(key); }

std::string_view Value::string_at(std::string_view key) const& noexcept {
    const Value* member = find(key);
    if (member == nullptr || !member->is_string()) return {};
    return std::get<std::string>(member->data_);
}

Value& Value::set(std::string_view key, Value value) {
    if (Value* existing = find(key)) return *existing = std::move(value);
    auto& members = as_object();
    members.emplace_back(std::string(key), std::move(value));
    return members.back().second;
}

namespace {

void write(std::string& out, const Value& value) { value.visit(Writer{out}); }

}  // namespace

Value parse(std::string_view text) { return Parser(text).parse_document(); }

std::string serialize(const Value& value) {
    std::string out;
    write(out, value);
    return out;
}

}  // namespace sentinela::json
