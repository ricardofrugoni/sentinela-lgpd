#include "sentinela/validators.hpp"

#include <algorithm>
#include <cstddef>

#include "ascii.hpp"

namespace sentinela::validate {
namespace {

constexpr std::size_t kCpfLength = 11;
constexpr std::size_t kCnpjLength = 14;
constexpr std::size_t kCnpjBaseLength = 12;

bool all_same(std::string_view s) noexcept {
    return std::all_of(s.begin(), s.end(), [&](char c) { return c == s.front(); });
}

bool all_digits(std::string_view s) noexcept { return std::all_of(s.begin(), s.end(), ascii::is_digit); }

int value_of(char c) noexcept { return c - '0'; }

int mod11_check_digit(int weighted_sum) noexcept {
    const int remainder = weighted_sum % 11;
    return remainder < 2 ? 0 : 11 - remainder;
}

int cpf_check_digit(std::string_view digits, std::size_t length) noexcept {
    int sum = 0;
    for (std::size_t i = 0; i < length; ++i) {
        sum += value_of(digits[i]) * static_cast<int>(length + 1 - i);
    }
    return mod11_check_digit(sum);
}

int cnpj_check_digit(std::string_view chars, std::size_t length) noexcept {
    int sum = 0;
    int weight = 2;
    for (std::size_t i = length; i-- > 0;) {
        sum += value_of(chars[i]) * weight;
        weight = weight == 9 ? 2 : weight + 1;
    }
    return mod11_check_digit(sum);
}

bool valid_cnpj_base(std::string_view base) noexcept {
    return std::all_of(base.begin(), base.end(), [](char c) { return ascii::is_digit(c) || ascii::is_upper(c); });
}

}  // namespace

bool cpf(std::string_view d) noexcept {
    if (d.size() != kCpfLength || !all_digits(d) || all_same(d)) return false;
    return cpf_check_digit(d, 9) == value_of(d[9]) && cpf_check_digit(d, 10) == value_of(d[10]);
}

bool cnpj(std::string_view c) noexcept {
    if (c.size() != kCnpjLength || all_same(c)) return false;
    if (!valid_cnpj_base(c.substr(0, kCnpjBaseLength)) || !all_digits(c.substr(kCnpjBaseLength))) return false;
    return cnpj_check_digit(c, 12) == value_of(c[12]) && cnpj_check_digit(c, 13) == value_of(c[13]);
}

bool luhn(std::string_view d) noexcept {
    if (d.empty() || !all_digits(d)) return false;
    int sum = 0;
    bool doubled = false;
    for (auto it = d.rbegin(); it != d.rend(); ++it) {
        int value = value_of(*it);
        if (doubled) value = value * 2 > 9 ? value * 2 - 9 : value * 2;
        sum += value;
        doubled = !doubled;
    }
    return sum % 10 == 0;
}

}  // namespace sentinela::validate
