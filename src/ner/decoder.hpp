#pragma once

#include <vector>

#include "ner/labels.hpp"
#include "ner/model_data.hpp"

namespace sentinela::ner {

struct Decoded {
    std::vector<Label> labels;
    std::vector<float> confidences;
};

// Viterbi: sequência de rótulos mais provável que respeita o esquema BIO.
[[nodiscard]] Decoded viterbi(const std::vector<LabelScores>& probabilities, const ModelData& model);

}  // namespace sentinela::ner
