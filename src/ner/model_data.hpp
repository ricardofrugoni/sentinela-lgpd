#pragma once

#include <array>
#include <iosfwd>
#include <memory>
#include <span>
#include <vector>

#include "ner/features.hpp"
#include "ner/labels.hpp"

namespace sentinela::ner {

using TransitionTable = std::array<float, kLabelCount * kLabelCount>;

[[nodiscard]] LabelScores softmax(const LabelScores& logits) noexcept;

// Regressão logística multinomial sobre features hasheadas + log-probabilidades de transição entre rótulos.
class ModelData {
public:
    explicit ModelData(unsigned hash_bits);

    [[nodiscard]] const FeatureExtractor& extractor() const noexcept { return extractor_; }

    [[nodiscard]] LabelScores logits(std::span<const std::uint32_t> features) const noexcept;
    void apply_gradient(std::span<const std::uint32_t> features, const LabelScores& gradient,
                        float learning_rate) noexcept;

    [[nodiscard]] float transition(Label from, Label to) const noexcept;
    void set_transitions(const TransitionTable& transitions) noexcept { transitions_ = transitions; }

    void write(std::ostream& out) const;
    [[nodiscard]] static std::unique_ptr<ModelData> read(std::istream& in);

private:
    FeatureExtractor extractor_;
    std::vector<float> weights_;
    TransitionTable transitions_{};
};

}  // namespace sentinela::ner
