#pragma once

#include <string>
#include <string_view>

#include "ascii.hpp"

// Suporte mínimo a UTF-8: letras acentuadas do português estão no bloco Latin-1 (lead byte 0xC3).
namespace sentinela::utf8 {

constexpr unsigned char kLatin1Lead = 0xC3;
constexpr unsigned char kLatin1UpperFirst = 0x80;
constexpr unsigned char kLatin1UpperLast = 0x9E;
constexpr unsigned char kLatin1LowerFirst = 0xA0;
constexpr unsigned char kLatin1LowerLast = 0xBE;
constexpr unsigned char kMultiplicationSign = 0x97;
constexpr unsigned char kDivisionSign = 0xB7;
constexpr unsigned char kCaseOffset = 0x20;

constexpr unsigned char byte(char c) noexcept { return static_cast<unsigned char>(c); }

constexpr bool is_continuation(char c) noexcept { return (byte(c) & 0xC0) == 0x80; }

constexpr bool is_word_char(char c) noexcept { return ascii::is_alnum(c) || byte(c) >= 0x80; }

constexpr bool is_latin1_upper(char lead, char next) noexcept {
    return byte(lead) == kLatin1Lead && byte(next) >= kLatin1UpperFirst && byte(next) <= kLatin1UpperLast &&
           byte(next) != kMultiplicationSign;
}

constexpr bool is_latin1_lower(char lead, char next) noexcept {
    return byte(lead) == kLatin1Lead && byte(next) >= kLatin1LowerFirst && byte(next) <= kLatin1LowerLast &&
           byte(next) != kDivisionSign;
}

inline bool starts_with_upper(std::string_view word) noexcept {
    if (word.empty()) return false;
    return ascii::is_upper(word[0]) || (word.size() >= 2 && is_latin1_upper(word[0], word[1]));
}

inline bool starts_with_lower(std::string_view word) noexcept {
    if (word.empty()) return false;
    return ascii::is_lower(word[0]) || (word.size() >= 2 && is_latin1_lower(word[0], word[1]));
}

inline void lower_in_place(std::string& word) {
    for (std::size_t i = 0; i < word.size(); ++i) {
        if (i + 1 < word.size() && is_latin1_upper(word[i], word[i + 1])) {
            word[i + 1] = static_cast<char>(byte(word[i + 1]) + kCaseOffset);
            ++i;
        } else {
            word[i] = ascii::to_lower(word[i]);
        }
    }
}

inline std::string to_lower(std::string_view word) {
    std::string lower(word);
    lower_in_place(lower);
    return lower;
}

inline std::string to_upper(std::string_view word) {
    std::string upper(word);
    for (std::size_t i = 0; i < upper.size(); ++i) {
        if (i + 1 < upper.size() && is_latin1_lower(upper[i], upper[i + 1])) {
            upper[i + 1] = static_cast<char>(byte(upper[i + 1]) - kCaseOffset);
            ++i;
        } else {
            upper[i] = ascii::to_upper(upper[i]);
        }
    }
    return upper;
}

}  // namespace sentinela::utf8
