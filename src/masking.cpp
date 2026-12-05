#include "sentinela/masking.hpp"

#include <algorithm>

#include "ascii.hpp"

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

}  // namespace

std::string mask(EntityType type, std::string_view original) {
    return type == EntityType::Email ? mask_email(original) : mask_alphanumerics(type, original);
}

}  // namespace sentinela
