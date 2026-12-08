#pragma once

#include <optional>
#include <string_view>
#include <vector>

#include "sentinela/detector.hpp"

namespace sentinela::detail {

// Padrão: 'd' dígito, 'L' letra maiúscula, 'X' dígito ou letra maiúscula, 'A' dígito ou letra;
// o resto é literal.
struct Shape {
    std::string_view pattern;
    bool formatted;
};

// Recebe o valor sem separadores; confiança 0 rejeita o candidato.
using Scorer = float (*)(std::string_view compact, bool formatted);

class ShapeDetector final : public Detector {
public:
    ShapeDetector(EntityType type, std::vector<Shape> shapes, Scorer scorer);

    void scan(std::string_view text, std::vector<Match>& out) const override;

private:
    [[nodiscard]] std::optional<Match> match_at(std::string_view text, std::size_t pos) const;

    EntityType type_;
    std::vector<Shape> shapes_;
    Scorer scorer_;
};

}  // namespace sentinela::detail
