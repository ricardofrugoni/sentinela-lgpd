#pragma once

#include <cstddef>
#include <string_view>

#include "ascii.hpp"

namespace sentinela::detail {

inline constexpr std::size_t npos = std::string_view::npos;

constexpr bool is_number_separator(char c) noexcept { return c == '.' || c == '-' || c == '/'; }

// Evita casar parte de um token maior, como "456.789.012-34" em "123.456.789.012-34".
inline bool left_boundary(std::string_view text, std::size_t i) noexcept {
    if (i == 0) return true;
    const char previous = text[i - 1];
    if (ascii::is_alnum(previous)) return false;
    return !(is_number_separator(previous) && i >= 2 && ascii::is_digit(text[i - 2]));
}

// Nenhum match começa no meio de uma sequência alfanumérica: dá para pular a palavra inteira.
inline std::size_t next_candidate_start(std::string_view text, std::size_t i) noexcept {
    if (!ascii::is_alnum(text[i])) return i + 1;
    while (i < text.size() && ascii::is_alnum(text[i])) ++i;
    return i;
}

inline bool right_boundary(std::string_view text, std::size_t end) noexcept {
    if (end >= text.size()) return true;
    const char next = text[end];
    if (ascii::is_alnum(next)) return false;
    return !(is_number_separator(next) && end + 1 < text.size() && ascii::is_digit(text[end + 1]));
}

}  // namespace sentinela::detail
