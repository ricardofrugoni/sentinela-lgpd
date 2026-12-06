#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "sentinela/ner/example.hpp"

namespace sentinela::training {

// Treino e teste usam nomes, ruas e frases disjuntos: o teste mede generalização, não memorização.
// TestInventedNames usa as frases do teste com nomes, sobrenomes e ruas inventados por sílabas,
// fora de qualquer léxico: mede o que o modelo reconhece só pelo contexto.
enum class Split { Train, Test, TestInventedNames };

[[nodiscard]] std::vector<ner::Example> generate_corpus(Split split, std::size_t count, std::uint64_t seed);

// Conjunto de avaliação para o benchmark: vocabulário do teste, identificadores estruturados válidos e anotados,
// e chamarizes inválidos (protocolos, códigos de barras) que não devem ser marcados. Não altera o corpus de treino.
[[nodiscard]] std::vector<ner::Example> generate_benchmark_corpus(std::size_t count, std::uint64_t seed);

}  // namespace sentinela::training
