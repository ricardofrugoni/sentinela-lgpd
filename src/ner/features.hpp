#pragma once

#include <bitset>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "sentinela/ner/tokenizer.hpp"

namespace sentinela::ner {

using FeatureIds = std::vector<std::uint32_t>;

namespace detail {

struct Hashed {
    std::uint64_t value;
};

// O que a extração precisa saber de cada token; o hash da palavra é calculado uma vez e usado pelos vizinhos.
struct TokenProperties {
    std::string lower;
    std::string shape;
    Hashed word_hash{};
    Hashed shape_hash{};
    std::size_t capitalized_before = 0;
    std::size_t capitalized_after = 0;
    std::size_t since_street_type = 0;  // 0 quando não há logradouro antes na mesma oração
    bool capitalized = false;
    bool all_upper = false;
    bool has_digit = false;
    bool punctuation = false;
    bool sentence_start = false;
    bool first_name = false;
    bool treatment = false;
    bool after_treatment = false;
};

}  // namespace detail

// Features de uma frase em um único buffer, sem uma alocação por token.
// As primeiras features de cada token dependem de qual é a palavra; o treino às vezes as esconde.
class SentenceFeatures {
public:
    [[nodiscard]] std::size_t size() const noexcept { return starts_.empty() ? 0 : starts_.size() - 1; }

    [[nodiscard]] std::span<const std::uint32_t> all(std::size_t token) const noexcept {
        return slice(starts_[token], starts_[token + 1]);
    }

    [[nodiscard]] std::span<const std::uint32_t> without_identity(std::size_t token) const noexcept {
        return slice(context_starts_[token], starts_[token + 1]);
    }

private:
    friend class FeatureExtractor;

    [[nodiscard]] std::span<const std::uint32_t> slice(std::uint32_t begin, std::uint32_t end) const noexcept {
        return std::span<const std::uint32_t>(ids_).subspan(begin, end - begin);
    }

    FeatureIds ids_;
    std::vector<std::uint32_t> starts_;
    std::vector<std::uint32_t> context_starts_;
    std::vector<detail::TokenProperties> properties_;
};

// Chave de léxico: minúsculas e sem acento. "Cláudia", "CLAUDIA" e "claudia" têm a mesma chave.
[[nodiscard]] std::uint64_t lexicon_key(std::string_view word) noexcept;

// Feature hashing: cada feature textual vira um índice em [0, 2^hash_bits), sem vocabulário.
// O léxico de prenomes vira uma feature de pertencimento: diz que a palavra é um prenome conhecido,
// sem dizer qual, para que nomes fora do léxico continuem sendo reconhecidos pelo contexto.
class FeatureExtractor {
public:
    explicit FeatureExtractor(unsigned hash_bits, std::vector<std::uint64_t> first_name_keys = {});

    [[nodiscard]] SentenceFeatures extract(std::string_view text, const std::vector<Token>& tokens) const;

    // Mesma extração, reaproveitando a memória de out entre frases.
    void extract(std::string_view text, const std::vector<Token>& tokens, SentenceFeatures& out) const;

    [[nodiscard]] unsigned hash_bits() const noexcept { return hash_bits_; }
    [[nodiscard]] std::size_t bucket_count() const noexcept { return std::size_t{1} << hash_bits_; }
    [[nodiscard]] const std::vector<std::uint64_t>& first_name_keys() const noexcept { return first_name_keys_; }

private:
    void describe(std::string_view text, const std::vector<Token>& tokens,
                  std::vector<detail::TokenProperties>& properties) const;

    [[nodiscard]] bool is_first_name(std::uint64_t key) const noexcept;

    static constexpr std::size_t kFilterBits = 4096;

    unsigned hash_bits_;
    std::vector<std::uint64_t> first_name_keys_;  // ordenado
    std::bitset<kFilterBits> first_name_filter_;   // descarta rápido a maioria das palavras
};

}  // namespace sentinela::ner
