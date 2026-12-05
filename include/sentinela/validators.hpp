#pragma once

#include <string_view>

namespace sentinela::validate {

[[nodiscard]] bool cpf(std::string_view digits) noexcept;

// Aceita o CNPJ alfanumérico (IN RFB 2.229/2024): cada caractere vale seu código ASCII menos 48.
[[nodiscard]] bool cnpj(std::string_view chars) noexcept;

[[nodiscard]] bool luhn(std::string_view digits) noexcept;

}  // namespace sentinela::validate
