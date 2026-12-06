#include "ner/decoder.hpp"

#include <limits>

namespace sentinela::ner {
namespace {

constexpr float kImpossible = -std::numeric_limits<float>::infinity();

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

void forward(const std::vector<LabelScores>& emissions, const ModelData& model, ViterbiWorkspace& lattice) {
    lattice.scores.resize(emissions.size());
    lattice.backpointers.resize(emissions.size());
    for (std::size_t t = 0; t < emissions.size(); ++t) {
        for (std::size_t l = 0; l < kLabelCount; ++l) {
            const Label to = label_at(l);
            const float emission = emissions[t][l];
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
}

Label best_final_label(const LabelScores& scores) noexcept {
    std::size_t best = 0;
    for (std::size_t l = 1; l < kLabelCount; ++l) {
        if (scores[l] > scores[best]) best = l;
    }
    return label_at(best);
}

}  // namespace

const std::vector<Label>& viterbi(const std::vector<LabelScores>& emissions, const ModelData& model,
                                  ViterbiWorkspace& workspace) {
    std::vector<Label>& labels = workspace.labels;
    labels.clear();
    if (emissions.empty()) return labels;

    forward(emissions, model, workspace);
    labels.resize(emissions.size());
    labels.back() = best_final_label(workspace.scores[emissions.size() - 1]);
    for (std::size_t t = emissions.size() - 1; t > 0; --t) {
        labels[t - 1] = workspace.backpointers[t][index_of(labels[t])];
    }
    return labels;
}

}  // namespace sentinela::ner
