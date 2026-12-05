#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "sentinela/ner/example.hpp"

namespace sentinela::training {

// Treino e teste usam nomes, ruas e frases disjuntos: o teste mede generalização, não memorização.
enum class Split { Train, Test };

[[nodiscard]] std::vector<ner::Example> generate_corpus(Split split, std::size_t count, std::uint64_t seed);

}  // namespace sentinela::training
