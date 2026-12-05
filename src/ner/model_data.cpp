#include "ner/model_data.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <string_view>

namespace sentinela::ner {
namespace {

static_assert(std::endian::native == std::endian::little, "o formato do modelo é little-endian");

constexpr std::string_view kMagic = "SNTLNER1";
constexpr std::uint32_t kFormatVersion = 1;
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

ModelData::ModelData(unsigned hash_bits)
    : extractor_(validated_hash_bits(hash_bits)), weights_(extractor_.bucket_count() * kLabelCount, 0.0f) {}

LabelScores ModelData::logits(std::span<const std::uint32_t> features) const noexcept {
    LabelScores scores{};
    for (const std::uint32_t feature : features) {
        const float* row = &weights_[feature * kLabelCount];
        for (std::size_t l = 0; l < kLabelCount; ++l) scores[l] += row[l];
    }
    return scores;
}

void ModelData::apply_gradient(std::span<const std::uint32_t> features, const LabelScores& gradient,
                               float learning_rate) noexcept {
    for (const std::uint32_t feature : features) {
        float* row = &weights_[feature * kLabelCount];
        for (std::size_t l = 0; l < kLabelCount; ++l) row[l] -= learning_rate * gradient[l];
    }
}

float ModelData::transition(Label from, Label to) const noexcept {
    return transitions_[index_of(from) * kLabelCount + index_of(to)];
}

void ModelData::write(std::ostream& out) const {
    out.write(kMagic.data(), static_cast<std::streamsize>(kMagic.size()));
    const std::uint32_t header[] = {kFormatVersion, extractor_.hash_bits(), static_cast<std::uint32_t>(kLabelCount)};
    write_raw(out, header, std::size(header));
    write_raw(out, transitions_.data(), transitions_.size());
    write_raw(out, weights_.data(), weights_.size());
    if (!out) throw std::runtime_error("falha ao gravar o modelo");
}

std::unique_ptr<ModelData> ModelData::read(std::istream& in) {
    std::array<char, kMagic.size()> magic{};
    read_raw(in, magic.data(), magic.size());
    require(std::string_view(magic.data(), magic.size()) == kMagic, "arquivo não é um modelo do Sentinela");
    require(read_u32(in) == kFormatVersion, "versão de modelo não suportada");
    const std::uint32_t hash_bits = read_u32(in);
    require(read_u32(in) == kLabelCount, "número de rótulos incompatível");

    auto data = std::make_unique<ModelData>(hash_bits);
    read_raw(in, data->transitions_.data(), data->transitions_.size());
    read_raw(in, data->weights_.data(), data->weights_.size());
    return data;
}

}  // namespace sentinela::ner
