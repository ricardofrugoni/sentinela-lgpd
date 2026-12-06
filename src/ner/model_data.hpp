#pragma once

#include <array>
#include <cstdint>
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
// Treina em float32; quantize() troca os pesos por int8 com uma escala por rótulo (4x menor, mais amigável ao cache).
class ModelData {
public:
    explicit ModelData(unsigned hash_bits, std::vector<std::uint64_t> first_name_keys = {});

    [[nodiscard]] const FeatureExtractor& extractor() const noexcept { return extractor_; }

    [[nodiscard]] LabelScores logits(std::span<const std::uint32_t> features) const noexcept;
    // Só para modelos em float32, antes de quantize().
    void apply_gradient(std::span<const std::uint32_t> features, const LabelScores& gradient,
                        float learning_rate) noexcept;

    void quantize();
    [[nodiscard]] bool quantized() const noexcept { return !quantized_weights_.empty(); }
    [[nodiscard]] std::size_t weight_bytes() const noexcept;

    [[nodiscard]] float transition(Label from, Label to) const noexcept {
        return transitions_[index_of(from) * kLabelCount + index_of(to)];
    }
    void set_transitions(const TransitionTable& transitions) noexcept { transitions_ = transitions; }

    void write(std::ostream& out) const;
    [[nodiscard]] static std::unique_ptr<ModelData> read(std::istream& in);

private:
    [[nodiscard]] LabelScores float_logits(std::span<const std::uint32_t> features) const noexcept;
    [[nodiscard]] LabelScores quantized_logits(std::span<const std::uint32_t> features) const noexcept;
    [[nodiscard]] static std::unique_ptr<ModelData> read_legacy(std::istream& in);

    FeatureExtractor extractor_;
    std::vector<float> weights_;
    std::vector<std::int8_t> quantized_weights_;
    LabelScores scales_{};
    TransitionTable transitions_{};
};

}  // namespace sentinela::ner
