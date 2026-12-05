#include "sentinela/masking.hpp"

#include <algorithm>

#include "ascii.hpp"
#include "utf8.hpp"

namespace sentinela {
namespace {

constexpr char kMaskChar = '*';
constexpr std::size_t kVisibleTrailingDigits = 4;
constexpr std::size_t kVisibleCepRegionDigits = 2;
constexpr std::size_t kCpfVisibleBegin = 3;
constexpr std::size_t kCpfVisibleEnd = 9;

bool stays_visible(EntityType type, std::size_t index, std::size_t total) noexcept {
    switch (type) {
        case EntityType::Cpf: return index >= kCpfVisibleBegin && index < kCpfVisibleEnd;
        case EntityType::Phone:
        case EntityType::CreditCard: return index + kVisibleTrailingDigits >= total;
        case EntityType::Cep: return index < kVisibleCepRegionDigits;
        default: return false;
    }
}

std::string mask_email(std::string_view original) {
    std::string masked(original);
    const std::size_t at = std::min(masked.find('@'), masked.size());
    for (std::size_t i = 1; i < at; ++i) masked[i] = kMaskChar;
    return masked;
}

std::string mask_alphanumerics(EntityType type, std::string_view original) {
    std::string masked(original);
    const auto total = static_cast<std::size_t>(std::count_if(masked.begin(), masked.end(), ascii::is_alnum));
    std::size_t index = 0;
    for (char& c : masked) {
        if (!ascii::is_alnum(c)) continue;
        if (!stays_visible(type, index, total)) c = kMaskChar;
        ++index;
    }
    return masked;
}

using KeepRule = bool (*)(std::size_t word, std::size_t letter);

bool keep_initials(std::size_t, std::size_t letter) noexcept { return letter == 0; }
bool keep_street_type(std::size_t word, std::size_t) noexcept { return word == 0; }

// Mascara por ponto de código, para não partir letras acentuadas.
std::string mask_words(std::string_view original, KeepRule keep) {
    std::string masked;
    masked.reserve(original.size());
    std::size_t word = 0;
    std::size_t letter = 0;
    bool in_word = false;
    bool keeping = false;
    for (const char c : original) {
        if (!utf8::is_word_char(c)) {
            word += in_word ? 1 : 0;
            in_word = false;
            masked.push_back(c);
        } else if (utf8::is_continuation(c)) {
            if (keeping) masked.push_back(c);
        } else {
            letter = in_word ? letter + 1 : 0;
            in_word = true;
            keeping = keep(word, letter);
            masked.push_back(keeping ? c : kMaskChar);
        }
    }
    return masked;
}

}  // namespace

std::string mask(EntityType type, std::string_view original) {
    switch (type) {
        case EntityType::Email: return mask_email(original);
        case EntityType::Person: return mask_words(original, keep_initials);
        case EntityType::Address: return mask_words(original, keep_street_type);
        default: return mask_alphanumerics(type, original);
    }
}

}  // namespace sentinela
