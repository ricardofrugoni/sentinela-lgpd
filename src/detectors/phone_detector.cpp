#include "detectors/phone_detector.hpp"

#include <array>
#include <optional>

#include "detectors/boundaries.hpp"

namespace sentinela::detail {
namespace {

namespace confidence {
constexpr float kWithCountryCode = 0.97f;
constexpr float kParenthesizedAreaCode = 0.95f;
constexpr float kFormattedWithAreaCode = 0.85f;
constexpr float kFormattedMobileWithoutAreaCode = 0.7f;
constexpr float kBareMobileWithAreaCode = 0.6f;
constexpr float kRejected = 0.0f;
}  // namespace confidence

constexpr std::size_t kMobileHeadLength = 5;
constexpr std::size_t kLandlineHeadLength = 4;
constexpr std::size_t kTailLength = 4;

enum class AreaCode { Absent, Parenthesized, Plain };

struct CountryCode {
    bool present;
    std::size_t next;
};

struct Prefix {
    AreaCode area_code;
    bool separated;
    std::size_t subscriber_start;
};

struct Subscriber {
    bool mobile;
    bool separated;
    std::size_t end;
};

constexpr std::array<bool, 100> make_area_code_table() {
    std::array<bool, 100> table{};
    constexpr int kAnatelCodes[] = {
        11, 12, 13, 14, 15, 16, 17, 18, 19, 21, 22, 24, 27, 28, 31, 32, 33,
        34, 35, 37, 38, 41, 42, 43, 44, 45, 46, 47, 48, 49, 51, 53, 54, 55,
        61, 62, 63, 64, 65, 66, 67, 68, 69, 71, 73, 74, 75, 77, 79, 81, 82,
        83, 84, 85, 86, 87, 88, 89, 91, 92, 93, 94, 95, 96, 97, 98, 99,
    };
    for (const int code : kAnatelCodes) table[static_cast<std::size_t>(code)] = true;
    return table;
}

constexpr auto kValidAreaCodes = make_area_code_table();

bool valid_area_code(char tens, char units) noexcept {
    return ascii::is_digit(tens) && ascii::is_digit(units) &&
           kValidAreaCodes[static_cast<std::size_t>((tens - '0') * 10 + (units - '0'))];
}

constexpr bool is_phone_separator(char c) noexcept { return c == ' ' || c == '-'; }

bool skip_separator(std::string_view text, std::size_t& p) noexcept {
    if (p < text.size() && is_phone_separator(text[p])) {
        ++p;
        return true;
    }
    return false;
}

bool skip_digits(std::string_view text, std::size_t& p, std::size_t count) noexcept {
    for (std::size_t k = 0; k < count; ++k, ++p) {
        if (p >= text.size() || !ascii::is_digit(text[p])) return false;
    }
    return true;
}

std::optional<CountryCode> read_country_code(std::string_view text, std::size_t p) noexcept {
    if (text[p] != '+') return CountryCode{false, p};
    if (text.substr(p, 3) != "+55") return std::nullopt;
    p += 3;
    skip_separator(text, p);
    return CountryCode{true, p};
}

std::optional<Prefix> read_area_code(std::string_view text, std::size_t p) noexcept {
    if (p < text.size() && text[p] == '(') {
        if (p + 3 >= text.size() || !valid_area_code(text[p + 1], text[p + 2]) || text[p + 3] != ')') {
            return std::nullopt;
        }
        std::size_t next = p + 4;
        if (next < text.size() && text[next] == ' ') ++next;
        return Prefix{AreaCode::Parenthesized, true, next};
    }
    if (p + 1 < text.size() && valid_area_code(text[p], text[p + 1])) {
        std::size_t next = p + 2;
        const bool separated = skip_separator(text, next);
        return Prefix{AreaCode::Plain, separated, next};
    }
    return std::nullopt;
}

std::optional<Subscriber> read_subscriber(std::string_view text, std::size_t p) noexcept {
    if (p >= text.size()) return std::nullopt;
    const bool mobile = text[p] == '9';
    const bool landline = text[p] >= '2' && text[p] <= '5';
    if (!mobile && !landline) return std::nullopt;

    if (!skip_digits(text, p, mobile ? kMobileHeadLength : kLandlineHeadLength)) return std::nullopt;
    const bool separated = skip_separator(text, p);
    if (!skip_digits(text, p, kTailLength)) return std::nullopt;
    return Subscriber{mobile, separated, p};
}

float score(bool has_country_code, const Prefix& prefix, const Subscriber& subscriber) noexcept {
    if (has_country_code) return confidence::kWithCountryCode;
    switch (prefix.area_code) {
        case AreaCode::Parenthesized: return confidence::kParenthesizedAreaCode;
        case AreaCode::Plain:
            if (prefix.separated || subscriber.separated) return confidence::kFormattedWithAreaCode;
            return subscriber.mobile ? confidence::kBareMobileWithAreaCode : confidence::kRejected;
        case AreaCode::Absent:
            return subscriber.mobile && subscriber.separated ? confidence::kFormattedMobileWithoutAreaCode
                                                             : confidence::kRejected;
    }
    return confidence::kRejected;
}

// O DDD é opcional, então "96808-8030" admite duas leituras: DDD 96 + "808-8030" ou celular sem DDD.
std::array<std::optional<Prefix>, 2> possible_prefixes(std::string_view text, const CountryCode& country) {
    std::optional<Prefix> without_area_code;
    if (!country.present) without_area_code = Prefix{AreaCode::Absent, false, country.next};
    return {read_area_code(text, country.next), without_area_code};
}

std::optional<Match> parse_phone(std::string_view text, std::size_t begin) {
    const auto country = read_country_code(text, begin);
    if (!country) return std::nullopt;

    for (const auto& prefix : possible_prefixes(text, *country)) {
        if (!prefix) continue;
        const auto subscriber = read_subscriber(text, prefix->subscriber_start);
        if (!subscriber || !right_boundary(text, subscriber->end)) continue;
        const float confidence = score(country->present, *prefix, *subscriber);
        if (confidence > confidence::kRejected) return Match{EntityType::Phone, begin, subscriber->end, confidence};
    }
    return std::nullopt;
}

bool may_start_phone(std::string_view text, std::size_t i) noexcept {
    const char c = text[i];
    return (c == '+' || c == '(' || ascii::is_digit(c)) && left_boundary(text, i);
}

}  // namespace

void PhoneDetector::scan(std::string_view text, std::vector<Match>& out) const {
    std::size_t i = 0;
    while (i < text.size()) {
        const auto match = may_start_phone(text, i) ? parse_phone(text, i) : std::nullopt;
        if (match) {
            out.push_back(*match);
            i = match->end;
        } else {
            i = next_candidate_start(text, i);
        }
    }
}

}  // namespace sentinela::detail
