#include "detectors/credit_card_detector.hpp"

#include <algorithm>
#include <array>
#include <string>

#include "detectors/boundaries.hpp"
#include "sentinela/validators.hpp"

namespace sentinela::detail {
namespace {

constexpr float kGroupedConfidence = 0.95f;
constexpr float kBareConfidence = 0.85f;
constexpr std::size_t kMinDigits = 13;
constexpr std::size_t kMaxDigits = 19;
constexpr std::size_t kMaxGroups = 8;
constexpr std::size_t kStandardGroupSize = 4;

struct DigitGroups {
    std::array<std::size_t, kMaxGroups> sizes{};
    std::size_t count = 0;
    bool overflow = false;
    std::string digits;
    std::size_t end = 0;
};

bool continues_group(std::string_view text, std::size_t p, char separator) noexcept {
    return p + 1 < text.size() && (text[p] == ' ' || text[p] == '-') && ascii::is_digit(text[p + 1]) &&
           (separator == 0 || separator == text[p]);
}

DigitGroups read_digit_groups(std::string_view text, std::size_t begin) {
    DigitGroups groups;
    char separator = 0;
    std::size_t p = begin;
    while (true) {
        const std::size_t start = p;
        while (p < text.size() && ascii::is_digit(text[p])) ++p;
        if (groups.count == kMaxGroups) {
            groups.overflow = true;
            break;
        }
        groups.sizes[groups.count++] = p - start;
        groups.digits.append(text.substr(start, p - start));
        if (!continues_group(text, p, separator)) break;
        separator = text[p++];
    }
    groups.end = p;
    return groups;
}

bool is_amex_or_diners_layout(const DigitGroups& g) noexcept {
    return g.count == 3 && g.sizes[0] == 4 && g.sizes[1] == 6 && (g.sizes[2] == 4 || g.sizes[2] == 5);
}

bool is_standard_layout(const DigitGroups& g) noexcept {
    const auto last = g.sizes.begin() + static_cast<std::ptrdiff_t>(g.count - 1);
    const bool leading_groups_full =
        std::all_of(g.sizes.begin(), last, [](std::size_t size) { return size == kStandardGroupSize; });
    return leading_groups_full && *last >= 1 && *last <= kStandardGroupSize;
}

bool has_card_layout(const DigitGroups& g) noexcept {
    return g.count == 1 || is_amex_or_diners_layout(g) || is_standard_layout(g);
}

int leading_number(std::string_view digits, std::size_t count) noexcept {
    int number = 0;
    for (std::size_t k = 0; k < count; ++k) number = number * 10 + (digits[k] - '0');
    return number;
}

bool known_issuer(std::string_view d) noexcept {
    switch (d[0]) {
        case '3': return d[1] == '0' || (d[1] >= '4' && d[1] <= '8');
        case '4':
        case '5':
        case '6': return true;
        case '2': return leading_number(d, 4) >= 2221 && leading_number(d, 4) <= 2720;
        default: return false;
    }
}

bool is_card_number(std::string_view text, const DigitGroups& g) {
    const std::size_t length = g.digits.size();
    return !g.overflow && length >= kMinDigits && length <= kMaxDigits && has_card_layout(g) &&
           right_boundary(text, g.end) && known_issuer(g.digits) && validate::luhn(g.digits);
}

}  // namespace

void CreditCardDetector::scan(std::string_view text, std::vector<Match>& out) const {
    std::size_t i = 0;
    while (i < text.size()) {
        if (!ascii::is_digit(text[i]) || !left_boundary(text, i)) {
            i = next_candidate_start(text, i);
            continue;
        }
        const DigitGroups groups = read_digit_groups(text, i);
        if (is_card_number(text, groups)) {
            const float confidence = groups.count > 1 ? kGroupedConfidence : kBareConfidence;
            out.push_back({EntityType::CreditCard, i, groups.end, confidence});
        }
        i = std::max(groups.end, i + 1);
    }
}

}  // namespace sentinela::detail
