#include "sentinela/json.hpp"

#include <stdexcept>

namespace sentinela::json {
namespace {

constexpr unsigned kHighSurrogateFirst = 0xD800;
constexpr unsigned kHighSurrogateLast = 0xDBFF;
constexpr unsigned kLowSurrogateFirst = 0xDC00;
constexpr unsigned kLowSurrogateLast = 0xDFFF;
constexpr unsigned kFirstControlCharAbove = 0x20;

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

private:
    [[noreturn]] void fail(const char* reason) const {
        throw std::runtime_error("JSON inválido (posição " + std::to_string(pos_) + "): " + reason);
    }

    void expect_end() {
        skip_whitespace();
        if (pos_ != text_.size()) fail("conteúdo após o fim do objeto");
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

}  // namespace sentinela::json
