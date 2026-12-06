#pragma once

#include <array>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "sentinela/types.hpp"

namespace sentinela {

struct RestoreReport {
    // Trechos com forma de token ausentes do mapa, como aparecem no texto e sem repetição.
    std::vector<std::string> unknown_tokens;
};

// Mapa reversível token <-> valor original. Contém os dados pessoais: proteja-o como o texto original.
class Vault {
public:
    // O mesmo valor recebe sempre o mesmo token, independente da formatação.
    std::string tokenize(EntityType type, std::string_view original);

    // Aceita variações que LLMs produzem: "cpf_1", "[ CPF 1 ]", "PHONE-1".
    [[nodiscard]] std::string restore(std::string_view text, RestoreReport* report = nullptr) const;

    [[nodiscard]] std::string to_json() const;

    // A numeração continua de onde parou, permitindo um único mapa por conversa.
    [[nodiscard]] static Vault from_json(std::string_view json);

    [[nodiscard]] std::size_t size() const noexcept { return tokens_.size(); }

private:
    void insert(EntityType type, std::string token, std::string original);

    std::unordered_map<std::string, std::string> token_by_key_;
    std::unordered_map<std::string, std::string> original_by_token_;
    std::vector<std::string> tokens_;
    std::array<std::size_t, kEntityTypeCount> counters_{};
};

}  // namespace sentinela
