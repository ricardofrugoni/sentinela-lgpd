#include "detectors/shape_detector.hpp"

#include <string>
#include <utility>

#include "detectors/boundaries.hpp"

namespace sentinela::detail {
namespace {

bool matches_class(char pattern, char c) noexcept {
    switch (pattern) {
        case 'd': return ascii::is_digit(c);
        case 'L': return ascii::is_upper(c);
        case 'X': return ascii::is_digit(c) || ascii::is_upper(c);
        case 'A': return ascii::is_alnum(c);
        default: return c == pattern;
    }
}

std::size_t match_shape(std::string_view text, std::size_t pos, std::string_view pattern) noexcept {
    if (text.size() - pos < pattern.size()) return npos;
    for (std::size_t k = 0; k < pattern.size(); ++k) {
        if (!matches_class(pattern[k], text[pos + k])) return npos;
    }
    return pos + pattern.size();
}

std::string strip_separators(std::string_view s) {
    std::string compact;
    compact.reserve(s.size());
    for (const char c : s) {
        if (ascii::is_alnum(c)) compact.push_back(c);
    }
    return compact;
}

}  // namespace

ShapeDetector::ShapeDetector(EntityType type, std::vector<Shape> shapes, Scorer scorer)
    : type_(type), shapes_(std::move(shapes)), scorer_(scorer) {}

void ShapeDetector::scan(std::string_view text, std::vector<Match>& out) const {
    std::size_t i = 0;
    while (i < text.size()) {
        const bool candidate = ascii::is_alnum(text[i]) && left_boundary(text, i);
        if (const auto match = candidate ? match_at(text, i) : std::nullopt) {
            out.push_back(*match);
            i = match->end;
        } else {
            i = next_candidate_start(text, i);
        }
    }
}

std::optional<Match> ShapeDetector::match_at(std::string_view text, std::size_t pos) const {
    for (const Shape& shape : shapes_) {
        const std::size_t end = match_shape(text, pos, shape.pattern);
        if (end == npos || !right_boundary(text, end)) continue;
        const float confidence = scorer_(strip_separators(text.substr(pos, end - pos)), shape.formatted);
        if (confidence > 0.0f) return Match{type_, pos, end, confidence};
    }
    return std::nullopt;
}

}  // namespace sentinela::detail
