#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sentinela::json {

[[nodiscard]] std::string escape(std::string_view s);

// Objeto plano com valores string: {"chave": "valor", ...}. Lança std::runtime_error se malformado.
[[nodiscard]] std::vector<std::pair<std::string, std::string>> parse_string_object(std::string_view text);

}  // namespace sentinela::json
