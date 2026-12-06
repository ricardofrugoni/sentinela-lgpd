#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace sentinela::cli {

// Senha do mapa: apagada da memória quando sai de escopo.
class Password {
public:
    explicit Password(std::string value);
    ~Password();
    Password(Password&& other) noexcept;
    Password& operator=(Password&& other) noexcept;
    Password(const Password&) = delete;
    Password& operator=(const Password&) = delete;

    [[nodiscard]] std::string_view view() const noexcept { return value_; }

private:
    std::string value_;
};

inline constexpr std::string_view kPasswordVariable = "SENTINELA_MAP_PASSWORD";

// Senha configurada sem interação: --password-file ou a variável de ambiente, nesta ordem.
// Nunca por argumento de linha de comando, que ficaria visível no ps e no histórico do shell.
[[nodiscard]] std::optional<Password> configured_password(const std::optional<std::string>& password_file);

// Pergunta no terminal (/dev/tty), sem eco. Funciona mesmo com a entrada padrão redirecionada.
[[nodiscard]] Password prompt_password(std::string_view question);

}  // namespace sentinela::cli
