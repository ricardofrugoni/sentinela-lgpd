#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

namespace sentinela::ner {

struct Token {
    std::size_t begin;
    std::size_t end;
    bool starts_line;

    [[nodiscard]] std::string_view text(std::string_view source) const noexcept {
        return source.substr(begin, end - begin);
    }
};

// Palavras (letras, dígitos e apóstrofo interno) e cada sinal de pontuação viram tokens.
[[nodiscard]] std::vector<Token> tokenize(std::string_view text);

}  // namespace sentinela::ner
