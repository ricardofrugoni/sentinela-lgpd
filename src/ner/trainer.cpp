#include "sentinela/ner/trainer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
#include <random>

#include "ner/labels.hpp"
#include "ner/model_data.hpp"
#include "sentinela/ner/tokenizer.hpp"

namespace sentinela::ner {
namespace {

constexpr float kImpossible = -std::numeric_limits<float>::infinity();
constexpr double kTransitionSmoothing = 1.0;

struct Sequence {
    SentenceFeatures features;
    std::vector<Label> labels;
};

Label gold_label(const Token& token, const std::vector<Match>& entities) noexcept {
    for (const Match& entity : entities) {
        if (token.begin >= entity.begin && token.end <= entity.end) {
            return token.begin == entity.begin ? begin_of(entity.type) : inside_of(entity.type);
        }
    }
    return Label::Outside;
}

Sequence prepare(const Example& example, const FeatureExtractor& extractor) {
    const auto tokens = tokenize(example.text);
    Sequence sequence{extractor.extract(example.text, tokens), {}};
    sequence.labels.reserve(tokens.size());
    for (const Token& token : tokens) sequence.labels.push_back(gold_label(token, example.entities));
    return sequence;
}

// Log-probabilidades de transição com suavização de Laplace; transições que quebram o BIO ficam impossíveis.
TransitionTable estimate_transitions(const std::vector<Sequence>& sequences) {
    std::array<double, kLabelCount * kLabelCount> counts{};
    for (const Sequence& sequence : sequences) {
        Label previous = Label::Outside;
        for (const Label label : sequence.labels) {
            ++counts[index_of(previous) * kLabelCount + index_of(label)];
            previous = label;
        }
    }

    TransitionTable table{};
    for (std::size_t from = 0; from < kLabelCount; ++from) {
        const auto row = counts.begin() + static_cast<std::ptrdiff_t>(from * kLabelCount);
        const double total = std::accumulate(row, row + kLabelCount, 0.0);
        for (std::size_t to = 0; to < kLabelCount; ++to) {
            const double probability =
                (row[static_cast<std::ptrdiff_t>(to)] + kTransitionSmoothing) / (total + kTransitionSmoothing * kLabelCount);
            table[from * kLabelCount + to] =
                valid_transition(label_at(from), label_at(to)) ? static_cast<float>(std::log(probability)) : kImpossible;
        }
    }
    return table;
}

// Esconder a identidade da palavra obriga o modelo a reconhecer pelo contexto nomes que nunca viu.
std::span<const std::uint32_t> visible_features(const SentenceFeatures& features, std::size_t token,
                                                bool hide_identity) noexcept {
    return hide_identity ? features.without_identity(token) : features.all(token);
}

// Gradiente da entropia cruzada da softmax: p - one_hot(rótulo correto).
void learn_token(ModelData& model, std::span<const std::uint32_t> features, Label gold, float learning_rate) {
    LabelScores gradient = softmax(model.logits(features));
    gradient[index_of(gold)] -= 1.0f;
    model.apply_gradient(features, gradient, learning_rate);
}

}  // namespace

Model train(const std::vector<Example>& examples, const TrainOptions& options) {
    std::vector<std::uint64_t> first_name_keys;
    for (const std::string& name : options.first_names) first_name_keys.push_back(lexicon_key(name));
    auto model = std::make_unique<ModelData>(options.hash_bits, std::move(first_name_keys));

    std::vector<Sequence> sequences;
    sequences.reserve(examples.size());
    for (const Example& example : examples) sequences.push_back(prepare(example, model->extractor()));
    model->set_transitions(estimate_transitions(sequences));

    std::vector<std::size_t> order(sequences.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::mt19937_64 random(options.seed);
    std::bernoulli_distribution hide_identity(options.identity_dropout);

    for (std::size_t epoch = 0; epoch < options.epochs; ++epoch) {
        std::shuffle(order.begin(), order.end(), random);
        const float learning_rate = options.learning_rate / (1.0f + static_cast<float>(epoch));
        for (const std::size_t index : order) {
            const Sequence& sequence = sequences[index];
            for (std::size_t t = 0; t < sequence.labels.size(); ++t) {
                const auto features = visible_features(sequence.features, t, hide_identity(random));
                learn_token(*model, features, sequence.labels[t], learning_rate);
            }
        }
    }
    return Model(std::move(model));
}

}  // namespace sentinela::ner
