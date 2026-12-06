#include "token_syntax.hpp"

#include "ascii.hpp"
#include "utf8.hpp"

namespace sentinela {
namespace {

constexpr std::size_t kMaxTypeNameLength = 8;  // "TELEFONE", "ENDERECO"
constexpr std::size_t kMaxNumberDigits = 9;

// "_" conta como parte da palavra para que "XCPF_1" e "CPF_1_2" não casem.
constexpr bool is_word_char(char c) noexcept { return utf8::is_word_char(c) || c == '_'; }

constexpr bool is_separator(char c, bool bracketed) noexcept {
    return c == '_' || c == '-' || (bracketed && c == ' ');
}

std::size_t skip_spaces(std::string_view text, std::size_t pos) noexcept {
    while (pos < text.size() && text[pos] == ' ') ++pos;
    return pos;
}

// Letras com hífen interno, para aceitar o apelido "E-MAIL" sem engolir o separador de "CPF-1".
std::size_t scan_type_name(std::string_view text, std::size_t pos) noexcept {
    std::size_t end = pos;
    while (end < text.size() && end - pos <= kMaxTypeNameLength) {
        const bool inner_hyphen =
            text[end] == '-' && end > pos && end + 1 < text.size() && ascii::is_alpha(text[end + 1]);
        if (!ascii::is_alpha(text[end]) && !inner_hyphen) break;
        ++end;
    }
    return end;
}

std::size_t scan_digits(std::string_view text, std::size_t pos) noexcept {
    while (pos < text.size() && ascii::is_digit(text[pos])) ++pos;
    return pos;
}

std::optional<std::size_t> parse_number(std::string_view digits) noexcept {
    if (digits.empty() || digits.size() > kMaxNumberDigits) return std::nullopt;
    std::size_t number = 0;
    for (const char c : digits) number = number * 10 + static_cast<std::size_t>(c - '0');
    return number;
}

}  // namespace

std::string format_token(TokenRef token) {
    return "[" + std::string(to_string(token.type)) + "_" + std::to_string(token.number) + "]";
}

std::optional<TokenRef> parse_token_at(std::string_view text, std::size_t pos, std::size_t& consumed) noexcept {
    if (pos >= text.size()) return std::nullopt;
    const bool bracketed = text[pos] == '[';
    if (!bracketed && pos > 0 && is_word_char(text[pos - 1])) return std::nullopt;

    const std::size_t type_begin = bracketed ? skip_spaces(text, pos + 1) : pos;
    const std::size_t type_end = scan_type_name(text, type_begin);
    if (type_end == type_begin || type_end - type_begin > kMaxTypeNameLength) return std::nullopt;
    if (type_end >= text.size() || !is_separator(text[type_end], bracketed)) return std::nullopt;

    const std::size_t number_end = scan_digits(text, type_end + 1);
    const auto number = parse_number(text.substr(type_end + 1, number_end - type_end - 1));
    if (!number) return std::nullopt;

    std::size_t end = number_end;
    if (bracketed) {
        end = skip_spaces(text, end);
        if (end >= text.size() || text[end] != ']') return std::nullopt;
        ++end;
    } else if (end < text.size() && is_word_char(text[end])) {
        return std::nullopt;
    }

    const auto type = parse_entity_type(text.substr(type_begin, type_end - type_begin));
    if (!type) return std::nullopt;
    consumed = end - pos;
    return TokenRef{*type, *number};
}

}  // namespace sentinela
