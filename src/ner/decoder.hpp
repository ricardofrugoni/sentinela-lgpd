#pragma once

#include <array>
#include <vector>

#include "ner/labels.hpp"
#include "ner/model_data.hpp"

namespace sentinela::ner {

// Memória do Viterbi reaproveitada entre frases.
struct ViterbiWorkspace {
    std::vector<LabelScores> scores;
    std::vector<std::array<Label, kLabelCount>> backpointers;
    std::vector<Label> labels;
};

// Viterbi: sequência de rótulos mais provável que respeita o esquema BIO.
// Aceita logits como emissão: a normalização da softmax é constante em cada token e não muda o melhor caminho.
const std::vector<Label>& viterbi(const std::vector<LabelScores>& emissions, const ModelData& model,
                                  ViterbiWorkspace& workspace);

}  // namespace sentinela::ner
