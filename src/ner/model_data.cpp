#include "ner/model_data.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace sentinela::ner {
namespace {

static_assert(std::endian::native == std::endian::little, "o formato do modelo é little-endian");

constexpr std::string_view kLegacyMagic = "SNTLNER1";
constexpr std::string_view kMagic = "SNTLNER2";
constexpr std::uint32_t kLegacyVersion = 1;
constexpr std::uint32_t kFormatVersion = 2;
constexpr std::uint32_t kMaxLexiconSize = 1u << 20;

enum class WeightKind : std::uint32_t { Float32 = 0, Int8 = 1 };
constexpr float kInt8Max = 127.0f;
constexpr unsigned kMinHashBits = 10;
constexpr unsigned kMaxHashBits = 24;

template <typename T>
void write_raw(std::ostream& out, const T* data, std::size_t count) {
    out.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(count * sizeof(T)));
}

template <typename T>
void read_raw(std::istream& in, T* data, std::size_t count) {
    in.read(reinterpret_cast<char*>(data), static_cast<std::streamsize>(count * sizeof(T)));
    if (!in) throw std::runtime_error("arquivo de modelo truncado");
}

std::uint32_t read_u32(std::istream& in) {
    std::uint32_t value = 0;
    read_raw(in, &value, 1);
    return value;
}

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

unsigned validated_hash_bits(unsigned hash_bits) {
    require(hash_bits >= kMinHashBits && hash_bits <= kMaxHashBits, "hash_bits fora do intervalo suportado");
    return hash_bits;
}

}  // namespace

LabelScores softmax(const LabelScores& logits) noexcept {
    const float max_logit = *std::max_element(logits.begin(), logits.end());
    LabelScores probabilities{};
    float total = 0.0f;
    for (std::size_t l = 0; l < kLabelCount; ++l) {
        probabilities[l] = std::exp(logits[l] - max_logit);
        total += probabilities[l];
    }
    for (float& p : probabilities) p /= total;
    return probabilities;
}

ModelData::ModelData(unsigned hash_bits, std::vector<std::uint64_t> first_name_keys)
    : extractor_(validated_hash_bits(hash_bits), std::move(first_name_keys)),
      weights_(extractor_.bucket_count() * kLabelCount, 0.0f) {
    scales_.fill(1.0f);
}

LabelScores ModelData::logits(std::span<const std::uint32_t> features) const noexcept {
    return quantized() ? quantized_logits(features) : float_logits(features);
}

LabelScores ModelData::float_logits(std::span<const std::uint32_t> features) const noexcept {
    LabelScores scores{};
    for (const std::uint32_t feature : features) {
        const float* row = &weights_[feature * kLabelCount];
        for (std::size_t l = 0; l < kLabelCount; ++l) scores[l] += row[l];
    }
    return scores;
}

// Soma inteira e uma multiplicação por rótulo no fim: a escala é a mesma para toda a coluna.
LabelScores ModelData::quantized_logits(std::span<const std::uint32_t> features) const noexcept {
    std::array<std::int32_t, kLabelCount> sums{};
    for (const std::uint32_t feature : features) {
        const std::int8_t* row = &quantized_weights_[feature * kLabelCount];
        for (std::size_t l = 0; l < kLabelCount; ++l) sums[l] += row[l];
    }
    LabelScores scores{};
    for (std::size_t l = 0; l < kLabelCount; ++l) scores[l] = static_cast<float>(sums[l]) * scales_[l];
    return scores;
}

void ModelData::quantize() {
    if (quantized()) return;
    LabelScores max_abs{};
    for (std::size_t i = 0; i < weights_.size(); ++i) {
        max_abs[i % kLabelCount] = std::max(max_abs[i % kLabelCount], std::abs(weights_[i]));
    }
    for (std::size_t l = 0; l < kLabelCount; ++l) scales_[l] = max_abs[l] > 0.0f ? max_abs[l] / kInt8Max : 1.0f;

    quantized_weights_.resize(weights_.size());
    for (std::size_t i = 0; i < weights_.size(); ++i) {
        const float scaled = std::round(weights_[i] / scales_[i % kLabelCount]);
        quantized_weights_[i] = static_cast<std::int8_t>(std::clamp(scaled, -kInt8Max, kInt8Max));
    }
    weights_.clear();
    weights_.shrink_to_fit();
}

std::size_t ModelData::weight_bytes() const noexcept {
    return quantized() ? quantized_weights_.size() : weights_.size() * sizeof(float);
}

void ModelData::apply_gradient(std::span<const std::uint32_t> features, const LabelScores& gradient,
                               float learning_rate) noexcept {
    for (const std::uint32_t feature : features) {
        float* row = &weights_[feature * kLabelCount];
        for (std::size_t l = 0; l < kLabelCount; ++l) row[l] -= learning_rate * gradient[l];
    }
}

// SNTLNER2: cabeçalho, transições, escalas, léxico de prenomes e pesos (float32 ou int8).
void ModelData::write(std::ostream& out) const {
    const auto& lexicon = extractor_.first_name_keys();
    out.write(kMagic.data(), static_cast<std::streamsize>(kMagic.size()));
    const WeightKind kind = quantized() ? WeightKind::Int8 : WeightKind::Float32;
    const std::uint32_t header[] = {kFormatVersion, extractor_.hash_bits(), static_cast<std::uint32_t>(kLabelCount),
                                    static_cast<std::uint32_t>(kind), static_cast<std::uint32_t>(lexicon.size())};
    write_raw(out, header, std::size(header));
    write_raw(out, transitions_.data(), transitions_.size());
    write_raw(out, scales_.data(), scales_.size());
    write_raw(out, lexicon.data(), lexicon.size());
    if (quantized()) {
        write_raw(out, quantized_weights_.data(), quantized_weights_.size());
    } else {
        write_raw(out, weights_.data(), weights_.size());
    }
    if (!out) throw std::runtime_error("falha ao gravar o modelo");
}

std::unique_ptr<ModelData> ModelData::read(std::istream& in) {
    std::array<char, kMagic.size()> magic_bytes{};
    read_raw(in, magic_bytes.data(), magic_bytes.size());
    const std::string_view magic(magic_bytes.data(), magic_bytes.size());
    if (magic == kLegacyMagic) return read_legacy(in);
    require(magic == kMagic, "arquivo não é um modelo do Sentinela");
    require(read_u32(in) == kFormatVersion, "versão de modelo não suportada");
    const std::uint32_t hash_bits = read_u32(in);
    require(read_u32(in) == kLabelCount, "número de rótulos incompatível");
    const std::uint32_t kind = read_u32(in);
    require(kind <= static_cast<std::uint32_t>(WeightKind::Int8), "tipo de peso desconhecido");
    const std::uint32_t lexicon_size = read_u32(in);
    require(lexicon_size <= kMaxLexiconSize, "léxico grande demais");

    TransitionTable transitions{};
    LabelScores scales{};
    std::vector<std::uint64_t> lexicon(lexicon_size);
    read_raw(in, transitions.data(), transitions.size());
    read_raw(in, scales.data(), scales.size());
    read_raw(in, lexicon.data(), lexicon.size());

    auto data = std::make_unique<ModelData>(hash_bits, std::move(lexicon));
    data->transitions_ = transitions;
    data->scales_ = scales;
    if (kind == static_cast<std::uint32_t>(WeightKind::Float32)) {
        read_raw(in, data->weights_.data(), data->weights_.size());
        return data;
    }
    data->quantized_weights_.resize(data->weights_.size());
    data->weights_.clear();
    data->weights_.shrink_to_fit();
    read_raw(in, data->quantized_weights_.data(), data->quantized_weights_.size());
    return data;
}

// SNTLNER1: pesos float32, sem léxico.
std::unique_ptr<ModelData> ModelData::read_legacy(std::istream& in) {
    require(read_u32(in) == kLegacyVersion, "versão de modelo não suportada");
    const std::uint32_t hash_bits = read_u32(in);
    require(read_u32(in) == kLabelCount, "número de rótulos incompatível");
    auto data = std::make_unique<ModelData>(hash_bits);
    read_raw(in, data->transitions_.data(), data->transitions_.size());
    read_raw(in, data->weights_.data(), data->weights_.size());
    return data;
}

}  // namespace sentinela::ner
