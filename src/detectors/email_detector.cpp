#include "detectors/email_detector.hpp"

#include <algorithm>

#include "detectors/boundaries.hpp"

namespace sentinela::detail {
namespace {

constexpr float kEmailConfidence = 0.95f;
constexpr std::size_t kMinTopLevelDomainLength = 2;

constexpr bool is_local_char(char c) noexcept {
    return ascii::is_alnum(c) || c == '.' || c == '_' || c == '%' || c == '+' || c == '-';
}

constexpr bool is_domain_char(char c) noexcept { return ascii::is_alnum(c) || c == '.' || c == '-'; }

bool valid_domain(std::string_view domain) noexcept {
    const std::size_t dot = domain.rfind('.');
    if (dot == npos || dot == 0 || domain.front() == '-' || domain.find("..") != npos) return false;
    const std::string_view top_level = domain.substr(dot + 1);
    return top_level.size() >= kMinTopLevelDomainLength &&
           std::all_of(top_level.begin(), top_level.end(), ascii::is_alpha);
}

std::size_t local_part_begin(std::string_view text, std::size_t at, std::size_t floor) noexcept {
    std::size_t begin = at;
    while (begin > floor && is_local_char(text[begin - 1])) --begin;
    while (begin < at && text[begin] == '.') ++begin;
    return begin;
}

std::size_t domain_end(std::string_view text, std::size_t at) noexcept {
    std::size_t end = at + 1;
    while (end < text.size() && is_domain_char(text[end])) ++end;
    while (end > at + 1 && (text[end - 1] == '.' || text[end - 1] == '-')) --end;
    return end;
}

}  // namespace

void EmailDetector::scan(std::string_view text, std::vector<Match>& out) const {
    std::size_t previous_end = 0;
    for (std::size_t at = text.find('@'); at != npos; at = text.find('@', at + 1)) {
        if (at < previous_end) continue;
        const std::size_t begin = local_part_begin(text, at, previous_end);
        const std::size_t end = domain_end(text, at);
        if (begin == at || !valid_domain(text.substr(at + 1, end - at - 1))) continue;
        out.push_back({EntityType::Email, begin, end, kEmailConfidence});
        previous_end = end;
    }
}

}  // namespace sentinela::detail
