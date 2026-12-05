#include "ner/decoder.hpp"

#include <cmath>
#include <limits>

namespace sentinela::ner {
namespace {

constexpr float kImpossible = -std::numeric_limits<float>::infinity();
constexpr float kMinProbability = 1e-12f;

float log_probability(float p) noexcept { return std::log(p < kMinProbability ? kMinProbability : p); }

struct Lattice {
    std::vector<LabelScores> scores;
    std::vector<std::array<Label, kLabelCount>> backpointers;
};

std::pair<float, Label> best_predecessor(const LabelScores& previous, Label to, const ModelData& model) {
    float best_score = kImpossible;
    Label best_label = Label::Outside;
    for (std::size_t k = 0; k < kLabelCount; ++k) {
        const Label from = label_at(k);
        if (!valid_transition(from, to)) continue;
        const float score = previous[k] + model.transition(from, to);
        if (score > best_score) {
            best_score = score;
            best_label = from;
        }
    }
    return {best_score, best_label};
}

Lattice forward(const std::vector<LabelScores>& probabilities, const ModelData& model) {
    Lattice lattice{std::vector<LabelScores>(probabilities.size()),
                    std::vector<std::array<Label, kLabelCount>>(probabilities.size())};
    for (std::size_t t = 0; t < probabilities.size(); ++t) {
        for (std::size_t l = 0; l < kLabelCount; ++l) {
            const Label to = label_at(l);
            const float emission = log_probability(probabilities[t][l]);
            if (t == 0) {
                lattice.scores[t][l] = valid_transition(Label::Outside, to)
                                           ? emission + model.transition(Label::Outside, to)
                                           : kImpossible;
                continue;
            }
            const auto [score, from] = best_predecessor(lattice.scores[t - 1], to, model);
            lattice.scores[t][l] = score + emission;
            lattice.backpointers[t][l] = from;
        }
    }
    return lattice;
}

Label best_final_label(const LabelScores& scores) noexcept {
    std::size_t best = 0;
    for (std::size_t l = 1; l < kLabelCount; ++l) {
        if (scores[l] > scores[best]) best = l;
    }
    return label_at(best);
}

}  // namespace

Decoded viterbi(const std::vector<LabelScores>& probabilities, const ModelData& model) {
    Decoded decoded;
    if (probabilities.empty()) return decoded;

    const Lattice lattice = forward(probabilities, model);
    decoded.labels.resize(probabilities.size());
    decoded.labels.back() = best_final_label(lattice.scores.back());
    for (std::size_t t = probabilities.size() - 1; t > 0; --t) {
        decoded.labels[t - 1] = lattice.backpointers[t][index_of(decoded.labels[t])];
    }

    decoded.confidences.reserve(probabilities.size());
    for (std::size_t t = 0; t < probabilities.size(); ++t) {
        decoded.confidences.push_back(probabilities[t][index_of(decoded.labels[t])]);
    }
    return decoded;
}

}  // namespace sentinela::ner
