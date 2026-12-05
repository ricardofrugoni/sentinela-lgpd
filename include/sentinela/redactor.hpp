#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "sentinela/types.hpp"
#include "sentinela/vault.hpp"

namespace sentinela {

class Replacement {
public:
    virtual ~Replacement() = default;
    [[nodiscard]] virtual std::string replace(EntityType type, std::string_view original) = 0;
};

// "[CPF_1]": reversível pelo Vault e mantém a distinção entre pessoas para o LLM.
class TokenReplacement final : public Replacement {
public:
    explicit TokenReplacement(Vault& vault) : vault_(vault) {}
    [[nodiscard]] std::string replace(EntityType type, std::string_view original) override;

private:
    Vault& vault_;
};

class MaskReplacement final : public Replacement {
public:
    [[nodiscard]] std::string replace(EntityType type, std::string_view original) override;
};

class LabelReplacement final : public Replacement {
public:
    [[nodiscard]] std::string replace(EntityType type, std::string_view original) override;
};

// Exige matches ordenados e sem sobreposição, como Scanner::scan os devolve.
[[nodiscard]] std::string redact(std::string_view text, const std::vector<Match>& matches, Replacement& replacement);

}  // namespace sentinela
