#pragma once

#include <string>
#include <string_view>

#include "sentinela/vault.hpp"

namespace sentinela {

// Restaura tokens em texto que chega em pedaços, como respostas em streaming de um LLM.
// Segura a cauda que ainda pode virar token ("[CP" + "F_1]") e emite o resto já restaurado.
// A concatenação das saídas de push() e finish() é igual a vault.restore() do texto inteiro.
class StreamRestorer {
public:
    explicit StreamRestorer(const Vault& vault, RestoreReport* report = nullptr) : vault_(vault), report_(report) {}

    [[nodiscard]] std::string push(std::string_view chunk);
    // Emite o que ficou retido. O objeto pode ser reutilizado depois.
    [[nodiscard]] std::string finish();

    [[nodiscard]] std::size_t pending_size() const noexcept { return pending_.size(); }

private:
    const Vault& vault_;
    RestoreReport* report_;
    std::string pending_;
};

}  // namespace sentinela
