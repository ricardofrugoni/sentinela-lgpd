#include "sentinela/ner/tokenizer.hpp"

#include "utf8.hpp"

namespace sentinela::ner {
namespace {

constexpr bool is_space(char c) noexcept { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

bool is_inner_apostrophe(std::string_view text, std::size_t i, std::size_t word_begin) noexcept {
    return text[i] == '\'' && i > word_begin && i + 1 < text.size() && utf8::is_word_char(text[i + 1]);
}

std::size_t word_end(std::string_view text, std::size_t begin) noexcept {
    std::size_t end = begin;
    while (end < text.size() && (utf8::is_word_char(text[end]) || is_inner_apostrophe(text, end, begin))) ++end;
    return end;
}

}  // namespace

std::vector<Token> tokenize(std::string_view text) {
    std::vector<Token> tokens;
    tokenize(text, tokens);
    return tokens;
}

void tokenize(std::string_view text, std::vector<Token>& tokens) {
    tokens.clear();
    bool line_start = true;
    std::size_t i = 0;
    while (i < text.size()) {
        if (is_space(text[i])) {
            line_start = line_start || text[i] == '\n';
            ++i;
            continue;
        }
        const std::size_t end = utf8::is_word_char(text[i]) ? word_end(text, i) : i + 1;
        tokens.push_back({i, end, line_start});
        line_start = false;
        i = end;
    }
}

}  // namespace sentinela::ner
