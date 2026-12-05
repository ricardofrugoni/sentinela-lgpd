#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "sentinela/ner/tokenizer.hpp"

namespace sentinela::ner {

using FeatureIds = std::vector<std::uint32_t>;

// As primeiras identity_count features dependem de qual é a palavra; o treino às vezes as esconde.
struct TokenFeatures {
    FeatureIds ids;
    std::size_t identity_count = 0;
};

// Feature hashing: cada feature textual vira um índice em [0, 2^hash_bits), sem vocabulário.
class FeatureExtractor {
public:
    explicit FeatureExtractor(unsigned hash_bits);

    [[nodiscard]] std::vector<TokenFeatures> extract(std::string_view text, const std::vector<Token>& tokens) const;

    [[nodiscard]] unsigned hash_bits() const noexcept { return hash_bits_; }
    [[nodiscard]] std::size_t bucket_count() const noexcept { return std::size_t{1} << hash_bits_; }

private:
    unsigned hash_bits_;
};

}  // namespace sentinela::ner
