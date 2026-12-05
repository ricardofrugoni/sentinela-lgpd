#pragma once

#include <cstddef>
#include <vector>

#include "sentinela/ner/example.hpp"
#include "sentinela/ner/model.hpp"

namespace sentinela::ner {

struct Scores {
    std::size_t true_positives = 0;
    std::size_t false_positives = 0;
    std::size_t false_negatives = 0;

    [[nodiscard]] double precision() const noexcept;
    [[nodiscard]] double recall() const noexcept;
    [[nodiscard]] double f1() const noexcept;
};

struct Evaluation {
    Scores person;
    Scores address;

    [[nodiscard]] Scores& of(EntityType type) noexcept { return type == EntityType::Address ? address : person; }
};

// Acerto só conta com tipo e limites exatos da entidade.
[[nodiscard]] Evaluation evaluate(const Model& model, const std::vector<Example>& examples);

}  // namespace sentinela::ner
