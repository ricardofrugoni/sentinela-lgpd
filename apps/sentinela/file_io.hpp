#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace sentinela::cli {

[[nodiscard]] std::string read_input(const std::optional<std::string>& path);
[[nodiscard]] std::string read_file(const std::string& path);

// Permissão 600 desde a criação, porque o mapa guarda os dados pessoais originais.
// Grava em um arquivo temporário e troca com rename: uma falha no meio não corrompe o mapa anterior.
void write_private_file(const std::string& path, std::string_view content);

}  // namespace sentinela::cli
