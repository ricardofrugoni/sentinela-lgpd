#include "sentinela/redactor.hpp"

#include <stdexcept>

#include "sentinela/masking.hpp"

namespace sentinela {
namespace {

void require_ordered(const Match& match, std::size_t cursor, std::size_t text_size) {
    if (match.begin < cursor || match.begin > match.end || match.end > text_size) {
        throw std::invalid_argument("matches devem estar ordenados, sem sobreposição e dentro do texto");
    }
}

}  // namespace

std::string TokenReplacement::replace(EntityType type, std::string_view original) {
    return vault_.tokenize(type, original);
}

std::string MaskReplacement::replace(EntityType type, std::string_view original) { return mask(type, original); }

std::string LabelReplacement::replace(EntityType type, std::string_view) {
    return "[" + std::string(to_string(type)) + "]";
}

std::string redact(std::string_view text, const std::vector<Match>& matches, Replacement& replacement) {
    std::string redacted;
    redacted.reserve(text.size());
    std::size_t cursor = 0;
    for (const Match& match : matches) {
        require_ordered(match, cursor, text.size());
        redacted.append(text.substr(cursor, match.begin - cursor));
        redacted += replacement.replace(match.type, text.substr(match.begin, match.length()));
        cursor = match.end;
    }
    redacted.append(text.substr(cursor));
    return redacted;
}

}  // namespace sentinela
