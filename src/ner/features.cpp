#include "ner/features.hpp"

#include <algorithm>
#include <array>
#include <string>

#include "utf8.hpp"

namespace sentinela::ner {
namespace {

constexpr std::uint64_t kFnvOffset = 14695981039346656037ull;
constexpr std::uint64_t kFnvPrime = 1099511628211ull;
constexpr char kFieldSeparator = '\x1f';
constexpr std::size_t kMaxAffixLength = 3;
constexpr std::string_view kBeforeText = "<s>";
constexpr std::string_view kAfterText = "</s>";

std::uint64_t fnv1a(std::string_view data, std::uint64_t hash = kFnvOffset) noexcept {
    for (const char c : data) {
        hash ^= utf8::byte(c);
        hash *= kFnvPrime;
    }
    return hash;
}

constexpr std::size_t kMaxRunLength = 3;
constexpr std::size_t kMaxStreetDistance = 8;
constexpr std::size_t kMaxAbbreviationLength = 3;
constexpr std::array<std::string_view, 5> kNameConnectors = {"da", "de", "do", "dos", "das"};
constexpr std::array<std::string_view, 12> kStreetTypes = {"rua",     "r",        "av",      "avenida",
                                                           "travessa", "tv",      "alameda", "estrada",
                                                           "praça",   "rodovia", "largo",   "rod"};

template <std::size_t N>
bool contains(const std::array<std::string_view, N>& words, std::string_view word) noexcept {
    return std::find(words.begin(), words.end(), word) != words.end();
}

struct TokenProperties {
    std::string lower;
    std::string shape;
    std::size_t capitalized_before = 0;
    std::size_t capitalized_after = 0;
    std::size_t since_street_type = 0;  // 0 quando não há logradouro antes na mesma oração
    bool capitalized = false;
    bool all_upper = false;
    bool has_digit = false;
    bool punctuation = false;
    bool sentence_start = false;
};

char shape_class(std::string_view word, std::size_t i) noexcept {
    const char c = word[i];
    if (ascii::is_upper(c)) return 'X';
    if (ascii::is_lower(c)) return 'x';
    if (ascii::is_digit(c)) return 'd';
    if (utf8::byte(c) < 0x80) return c;
    return i + 1 < word.size() && utf8::is_latin1_upper(c, word[i + 1]) ? 'X' : 'x';
}

// "Maria" -> "Xx", "302" -> "d", "BRA2E19" -> "XdXd": runs repetidos colapsam.
std::string shape_of(std::string_view word) {
    std::string shape;
    for (std::size_t i = 0; i < word.size(); ++i) {
        if (utf8::is_continuation(word[i])) continue;
        const char cls = shape_class(word, i);
        if (shape.empty() || shape.back() != cls) shape.push_back(cls);
    }
    return shape;
}

bool is_clause_end(std::string_view token) noexcept {
    return token == "." || token == "!" || token == "?" || token == ":" || token == ";";
}

// "Av." e "Dra." não encerram a frase: o ponto vem depois de uma palavra curta capitalizada.
bool is_sentence_end(std::string_view text, const std::vector<Token>& tokens, std::size_t i) noexcept {
    const std::string_view token = tokens[i].text(text);
    if (!is_clause_end(token)) return false;
    if (token != "." || i == 0) return true;
    const std::string_view previous = tokens[i - 1].text(text);
    return !(utf8::starts_with_upper(previous) && previous.size() <= kMaxAbbreviationLength);
}

bool has_lower_letter(std::string_view word) noexcept {
    for (std::size_t i = 0; i < word.size(); ++i) {
        if (utf8::starts_with_lower(word.substr(i))) return true;
    }
    return false;
}

bool continues_name(const TokenProperties& token) noexcept {
    return token.capitalized || contains(kNameConnectors, token.lower);
}

void measure_street_distance(std::vector<TokenProperties>& properties) {
    std::size_t distance = 0;
    for (TokenProperties& token : properties) {
        if (token.sentence_start) distance = 0;
        token.since_street_type = distance;
        if (contains(kStreetTypes, token.lower)) {
            distance = 1;
        } else if (distance > 0) {
            distance = std::min(distance + 1, kMaxStreetDistance);
        }
    }
}

// Quantas palavras com cara de nome ("Maria", "da", "Silva") vêm antes e depois de cada token.
void measure_capitalized_runs(std::vector<TokenProperties>& properties) {
    for (std::size_t i = 1; i < properties.size(); ++i) {
        const TokenProperties& previous = properties[i - 1];
        properties[i].capitalized_before = continues_name(previous) ? previous.capitalized_before + 1 : 0;
    }
    for (std::size_t i = properties.size(); i-- > 1;) {
        const TokenProperties& next = properties[i];
        properties[i - 1].capitalized_after = continues_name(next) ? next.capitalized_after + 1 : 0;
    }
}

std::vector<TokenProperties> describe(std::string_view text, const std::vector<Token>& tokens) {
    std::vector<TokenProperties> properties(tokens.size());
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const std::string_view word = tokens[i].text(text);
        TokenProperties& p = properties[i];
        p.lower = utf8::to_lower(word);
        p.shape = shape_of(word);
        p.capitalized = utf8::starts_with_upper(word);
        p.all_upper = p.capitalized && word.size() > 1 && !has_lower_letter(word);
        p.has_digit = p.shape.find('d') != std::string::npos;
        p.punctuation = !utf8::is_word_char(word.front());
        p.sentence_start = tokens[i].starts_line || i == 0 || is_sentence_end(text, tokens, i - 1);
    }
    measure_capitalized_runs(properties);
    measure_street_distance(properties);
    return properties;
}

class FeatureWriter {
public:
    FeatureWriter(FeatureIds& out, std::uint64_t mask) : out_(out), mask_(mask) {}

    void add(std::string_view name, std::string_view value = {}) {
        std::uint64_t hash = fnv1a(name);
        hash ^= static_cast<unsigned char>(kFieldSeparator);
        hash = fnv1a(value, hash * kFnvPrime);
        out_.push_back(static_cast<std::uint32_t>((hash ^ (hash >> 32)) & mask_));
    }

    void add_if(bool condition, std::string_view name) {
        if (condition) add(name);
    }

private:
    FeatureIds& out_;
    std::uint64_t mask_;
};

class TokenContext {
public:
    TokenContext(const std::vector<TokenProperties>& tokens, std::size_t index) : tokens_(tokens), index_(index) {}

    [[nodiscard]] const TokenProperties* at(int offset) const noexcept {
        const auto position = static_cast<std::ptrdiff_t>(index_) + offset;
        if (position < 0 || position >= static_cast<std::ptrdiff_t>(tokens_.size())) return nullptr;
        return &tokens_[static_cast<std::size_t>(position)];
    }

    [[nodiscard]] std::string_view word(int offset) const noexcept {
        const TokenProperties* token = at(offset);
        if (token) return token->lower;
        return offset < 0 ? kBeforeText : kAfterText;
    }

    [[nodiscard]] std::string_view shape(int offset) const noexcept {
        const TokenProperties* token = at(offset);
        return token ? std::string_view(token->shape) : word(offset);
    }

    [[nodiscard]] char capitalization(int offset) const noexcept {
        const TokenProperties* token = at(offset);
        return token && token->capitalized ? 'C' : '-';
    }

private:
    const std::vector<TokenProperties>& tokens_;
    std::size_t index_;
};

void add_identity_features(FeatureWriter& f, const TokenContext& c) {
    static constexpr std::array<std::string_view, kMaxAffixLength> kPrefixNames = {"p1", "p2", "p3"};
    static constexpr std::array<std::string_view, kMaxAffixLength> kSuffixNames = {"s1", "s2", "s3"};
    const std::string_view word = c.word(0);
    f.add("w", word);
    for (std::size_t k = 1; k <= kMaxAffixLength && k <= word.size(); ++k) {
        f.add(kPrefixNames[k - 1], word.substr(0, k));
        f.add(kSuffixNames[k - 1], word.substr(word.size() - k));
    }
    f.add("w-1|w", std::string(c.word(-1)) + '|' + std::string(word));
    f.add("w|w+1", std::string(word) + '|' + std::string(c.word(1)));
}

void add_lexical_features(FeatureWriter& f, const TokenProperties& t) {
    f.add("bias");
    f.add("shape", t.shape);
    f.add_if(t.capitalized, "cap");
    f.add_if(t.capitalized && !t.sentence_start, "cap_mid");
    f.add_if(t.all_upper, "upper");
    f.add_if(t.has_digit, "digit");
    f.add_if(t.punctuation, "punct");
    f.add_if(t.sentence_start, "start");
    const std::array run = {static_cast<char>('0' + std::min(t.capitalized_before, kMaxRunLength)),
                            static_cast<char>('0' + std::min(t.capitalized_after, kMaxRunLength)), t.capitalized ? 'C' : '-'};
    f.add("run", std::string_view(run.data(), run.size()));
    const std::string street = std::to_string(t.since_street_type);
    f.add("street", street);
    f.add("street|shape", street + '|' + t.shape);
}

void add_context_features(FeatureWriter& f, const TokenContext& c) {
    f.add("w-2", c.word(-2));
    f.add("w-1", c.word(-1));
    f.add("w+1", c.word(1));
    f.add("w+2", c.word(2));
    f.add("shape-1", c.shape(-1));
    f.add("shape+1", c.shape(1));
    f.add("w-2|w-1", std::string(c.word(-2)) + '|' + std::string(c.word(-1)));
    const std::array caps = {c.capitalization(-1), c.capitalization(0), c.capitalization(1)};
    f.add("caps", std::string_view(caps.data(), caps.size()));
}

}  // namespace

FeatureExtractor::FeatureExtractor(unsigned hash_bits) : hash_bits_(hash_bits) {}

std::vector<TokenFeatures> FeatureExtractor::extract(std::string_view text, const std::vector<Token>& tokens) const {
    const auto properties = describe(text, tokens);
    std::vector<TokenFeatures> features(tokens.size());
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const TokenContext context(properties, i);
        FeatureWriter writer(features[i].ids, bucket_count() - 1);
        add_identity_features(writer, context);
        features[i].identity_count = features[i].ids.size();
        add_lexical_features(writer, properties[i]);
        add_context_features(writer, context);
    }
    return features;
}

}  // namespace sentinela::ner
