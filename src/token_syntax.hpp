#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "sentinela/types.hpp"

namespace sentinela {

struct TokenRef {
    EntityType type;
    std::size_t number;
};

// Forma canônica: "[TIPO_N]".
[[nodiscard]] std::string format_token(TokenRef token);

// Reconhece um token em text[pos], inclusive variações que LLMs costumam produzir:
// caixa, colchetes e espaços opcionais, separador "_", "-" ou espaço e apelidos de tipo.
// Sem colchetes, exige palavra inteira e não aceita espaço como separador ("Nome 1" é prosa comum).
// Em caso de sucesso, consumed recebe o tamanho do trecho reconhecido.
[[nodiscard]] std::optional<TokenRef> parse_token_at(std::string_view text, std::size_t pos,
                                                     std::size_t& consumed) noexcept;

}  // namespace sentinela
