#include "ner/features.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

#include "utf8.hpp"

namespace sentinela::ner {
namespace {

constexpr std::uint64_t kFnvOffset = 14695981039346656037ull;
constexpr std::uint64_t kFnvPrime = 1099511628211ull;
constexpr char kFieldSeparator = '\x1f';
constexpr std::size_t kMaxAffixLength = 3;
constexpr std::string_view kBeforeText = "<s>";
constexpr std::string_view kAfterText = "</s>";

constexpr std::uint64_t fnv1a(std::string_view data, std::uint64_t hash = kFnvOffset) noexcept {
    for (const char c : data) {
        hash ^= utf8::byte(c);
        hash *= kFnvPrime;
    }
    return hash;
}

constexpr std::uint64_t mix(std::uint64_t hash, char c) noexcept { return (hash ^ utf8::byte(c)) * kFnvPrime; }

// Segundo byte de uma letra Latin-1 minúscula (lead 0xC3) para a letra ASCII sem acento; 0 se não houver.
constexpr char without_accent(unsigned char second) noexcept {
    if (second >= 0xA0 && second <= 0xA5) return 'a';
    if (second == 0xA7) return 'c';
    if (second >= 0xA8 && second <= 0xAB) return 'e';
    if (second >= 0xAC && second <= 0xAF) return 'i';
    if (second == 0xB1) return 'n';
    if (second >= 0xB2 && second <= 0xB6) return 'o';
    if (second >= 0xB9 && second <= 0xBC) return 'u';
    return 0;
}

constexpr std::uint64_t folded_hash(std::string_view word) noexcept {
    std::uint64_t hash = kFnvOffset;
    for (std::size_t i = 0; i < word.size(); ++i) {
        char c = word[i];
        if (utf8::byte(c) == utf8::kLatin1Lead && i + 1 < word.size()) {
            unsigned char second = utf8::byte(word[i + 1]);
            if (second >= utf8::kLatin1UpperFirst && second <= utf8::kLatin1UpperLast) second += utf8::kCaseOffset;
            if (const char plain = without_accent(second)) {
                c = plain;
                ++i;
            }
        }
        hash = mix(hash, ascii::to_lower(c));
    }
    return hash;
}

// Tratamentos e vocativos que antecedem nomes, mas não fazem parte deles.
constexpr std::array kTreatmentKeys = {
    folded_hash("sr"),      folded_hash("sra"),     folded_hash("srta"),    folded_hash("dr"),
    folded_hash("dra"),     folded_hash("prof"),    folded_hash("profa"),   folded_hash("senhor"),
    folded_hash("senhora"), folded_hash("dona"),    folded_hash("dom"),     folded_hash("doutor"),
    folded_hash("doutora"), folded_hash("prezado"), folded_hash("prezada"), folded_hash("caro"),
    folded_hash("cara"),    folded_hash("cliente"), folded_hash("titular"),
};

// Finalizador do splitmix64: combina hashes já calculados sem repassar os bytes da palavra.
constexpr std::uint64_t combine(std::uint64_t hash, std::uint64_t part) noexcept {
    std::uint64_t x = hash ^ (part + 0x9e3779b97f4a7c15ull + (hash << 6) + (hash >> 2));
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}

constexpr std::uint64_t kBeforeTextHash = fnv1a(kBeforeText);
constexpr std::uint64_t kAfterTextHash = fnv1a(kAfterText);

using detail::Hashed;
using detail::TokenProperties;

// O hash do nome da feature é calculado em tempo de compilação.
struct FeatureName {
    template <std::size_t N>
    consteval FeatureName(const char (&name)[N]) : seed(mix(fnv1a(std::string_view(name, N - 1)), kFieldSeparator)) {}
    std::uint64_t seed;
};

// FNV-1a incremental de "nome\x1fvalor": compõe features sem montar strings.
class FeatureHash {
public:
    explicit constexpr FeatureHash(FeatureName name) noexcept : hash_(name.seed) {}

    FeatureHash& operator<<(std::string_view part) noexcept {
        hash_ = fnv1a(part, hash_);
        return *this;
    }

    FeatureHash& operator<<(char c) noexcept {
        hash_ = mix(hash_, c);
        return *this;
    }

    FeatureHash& operator<<(Hashed part) noexcept {
        hash_ = combine(hash_, part.value);
        return *this;
    }

    [[nodiscard]] std::uint64_t value() const noexcept { return hash_; }

private:
    std::uint64_t hash_;
};

class FeatureWriter {
public:
    FeatureWriter(FeatureIds& out, std::uint64_t mask) : out_(out), mask_(mask) {}

    void add(FeatureName name, std::string_view value = {}) { push(FeatureHash(name) << value); }
    void add(FeatureName name, Hashed value) { push(FeatureHash(name) << value); }
    void add(FeatureName name, Hashed first, Hashed second) { push(FeatureHash(name) << first << second); }

    void add_if(bool condition, FeatureName name) {
        if (condition) add(name);
    }

private:
    void push(const FeatureHash& feature) {
        const std::uint64_t hash = feature.value();
        out_.push_back(static_cast<std::uint32_t>((hash ^ (hash >> 32)) & mask_));
    }

    FeatureIds& out_;
    std::uint64_t mask_;
};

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

char shape_class(std::string_view word, std::size_t i) noexcept {
    const char c = word[i];
    if (ascii::is_upper(c)) return 'X';
    if (ascii::is_lower(c)) return 'x';
    if (ascii::is_digit(c)) return 'd';
    if (utf8::byte(c) < 0x80) return c;
    return i + 1 < word.size() && utf8::is_latin1_upper(c, word[i + 1]) ? 'X' : 'x';
}

// "Maria" -> "Xx", "302" -> "d", "BRA2E19" -> "XdXd": runs repetidos colapsam.
void write_shape(std::string_view word, std::string& shape) {
    shape.clear();
    for (std::size_t i = 0; i < word.size(); ++i) {
        if (utf8::is_continuation(word[i])) continue;
        const char cls = shape_class(word, i);
        if (shape.empty() || shape.back() != cls) shape.push_back(cls);
    }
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

bool is_ascii(std::string_view word) noexcept {
    return std::all_of(word.begin(), word.end(), [](char c) { return utf8::byte(c) < 0x80; });
}

// "Sr. Nome" e "Prezado Nome": o ponto da abreviação não separa o tratamento do nome.
void mark_after_treatment(std::string_view text, const std::vector<Token>& tokens,
                          std::vector<TokenProperties>& properties) {
    for (std::size_t i = 1; i < properties.size(); ++i) {
        std::size_t previous = i - 1;
        if (tokens[previous].text(text) == "." && previous > 0) --previous;
        properties[i].after_treatment = properties[previous].treatment;
    }
}

}  // namespace

std::uint64_t lexicon_key(std::string_view word) noexcept { return folded_hash(word); }

FeatureExtractor::FeatureExtractor(unsigned hash_bits, std::vector<std::uint64_t> first_name_keys)
    : hash_bits_(hash_bits), first_name_keys_(std::move(first_name_keys)) {
    std::sort(first_name_keys_.begin(), first_name_keys_.end());
    for (const std::uint64_t key : first_name_keys_) first_name_filter_.set(key % kFilterBits);
}

bool FeatureExtractor::is_first_name(std::uint64_t key) const noexcept {
    return first_name_filter_.test(key % kFilterBits) &&
           std::binary_search(first_name_keys_.begin(), first_name_keys_.end(), key);
}

// Reaproveita as strings de properties: depois das primeiras frases, não há mais alocação.
void FeatureExtractor::describe(std::string_view text, const std::vector<Token>& tokens,
                                std::vector<TokenProperties>& properties) const {
    properties.resize(tokens.size());
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const std::string_view word = tokens[i].text(text);
        TokenProperties& p = properties[i];
        p.lower.assign(word);
        utf8::lower_in_place(p.lower);
        write_shape(word, p.shape);
        p.capitalized_before = 0;
        p.capitalized_after = 0;
        p.after_treatment = false;
        p.word_hash = {fnv1a(p.lower)};
        p.shape_hash = {fnv1a(p.shape)};
        // Sem acentos, a chave de léxico coincide com o hash da palavra e não precisa de outra passada.
        const std::uint64_t key = is_ascii(p.lower) ? p.word_hash.value : lexicon_key(p.lower);
        p.treatment = std::find(kTreatmentKeys.begin(), kTreatmentKeys.end(), key) != kTreatmentKeys.end();
        p.first_name = is_first_name(key);
        p.capitalized = utf8::starts_with_upper(word);
        p.all_upper = p.capitalized && word.size() > 1 && !has_lower_letter(word);
        p.has_digit = p.shape.find('d') != std::string::npos;
        p.punctuation = !utf8::is_word_char(word.front());
        p.sentence_start = tokens[i].starts_line || i == 0 || is_sentence_end(text, tokens, i - 1);
    }
    measure_capitalized_runs(properties);
    measure_street_distance(properties);
    mark_after_treatment(text, tokens, properties);
}

namespace {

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

    [[nodiscard]] Hashed word_hash(int offset) const noexcept {
        const TokenProperties* token = at(offset);
        if (token) return token->word_hash;
        return {offset < 0 ? kBeforeTextHash : kAfterTextHash};
    }

    [[nodiscard]] Hashed shape_hash(int offset) const noexcept {
        const TokenProperties* token = at(offset);
        return token ? token->shape_hash : word_hash(offset);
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
    static constexpr std::array<FeatureName, kMaxAffixLength> kPrefixNames = {FeatureName("p1"), FeatureName("p2"),
                                                                             FeatureName("p3")};
    static constexpr std::array<FeatureName, kMaxAffixLength> kSuffixNames = {FeatureName("s1"), FeatureName("s2"),
                                                                             FeatureName("s3")};
    const std::string_view word = c.word(0);
    f.add("w", c.word_hash(0));
    for (std::size_t k = 1; k <= kMaxAffixLength && k <= word.size(); ++k) {
        f.add(kPrefixNames[k - 1], word.substr(0, k));
        f.add(kSuffixNames[k - 1], word.substr(word.size() - k));
    }
    f.add("w-1|w", c.word_hash(-1), c.word_hash(0));
    f.add("w|w+1", c.word_hash(0), c.word_hash(1));
}

void add_lexical_features(FeatureWriter& f, const TokenProperties& t) {
    f.add("bias");
    f.add("shape", t.shape_hash);
    f.add_if(t.capitalized, "cap");
    f.add_if(t.capitalized && !t.sentence_start, "cap_mid");
    f.add_if(t.all_upper, "upper");
    f.add_if(t.has_digit, "digit");
    f.add_if(t.punctuation, "punct");
    f.add_if(t.sentence_start, "start");
    const std::array run = {static_cast<char>('0' + std::min(t.capitalized_before, kMaxRunLength)),
                            static_cast<char>('0' + std::min(t.capitalized_after, kMaxRunLength)), t.capitalized ? 'C' : '-'};
    f.add("run", std::string_view(run.data(), run.size()));
    const Hashed street{t.since_street_type};
    f.add("street", street);
    f.add("street|shape", street, t.shape_hash);
    f.add_if(t.first_name, "first_name");
    f.add_if(t.first_name && t.capitalized, "first_name|cap");
    f.add_if(t.treatment, "treatment");
    f.add_if(t.after_treatment, "after_treatment");
}

void add_context_features(FeatureWriter& f, const TokenContext& c) {
    f.add("w-2", c.word_hash(-2));
    f.add("w-1", c.word_hash(-1));
    f.add("w+1", c.word_hash(1));
    f.add("w+2", c.word_hash(2));
    f.add("shape-1", c.shape_hash(-1));
    f.add("shape+1", c.shape_hash(1));
    f.add("w-2|w-1", c.word_hash(-2), c.word_hash(-1));
    const std::array caps = {c.capitalization(-1), c.capitalization(0), c.capitalization(1)};
    f.add("caps", std::string_view(caps.data(), caps.size()));
    const TokenProperties* previous = c.at(-1);
    const TokenProperties* next = c.at(1);
    f.add_if(previous && previous->first_name, "first_name-1");
    f.add_if(next && next->first_name, "first_name+1");
}

}  // namespace

SentenceFeatures FeatureExtractor::extract(std::string_view text, const std::vector<Token>& tokens) const {
    SentenceFeatures features;
    extract(text, tokens, features);
    return features;
}

void FeatureExtractor::extract(std::string_view text, const std::vector<Token>& tokens, SentenceFeatures& out) const {
    describe(text, tokens, out.properties_);
    out.ids_.clear();
    out.starts_.clear();
    out.context_starts_.clear();
    FeatureWriter writer(out.ids_, bucket_count() - 1);
    const auto position = [&] { return static_cast<std::uint32_t>(out.ids_.size()); };
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const TokenContext context(out.properties_, i);
        out.starts_.push_back(position());
        add_identity_features(writer, context);
        out.context_starts_.push_back(position());
        add_lexical_features(writer, out.properties_[i]);
        add_context_features(writer, context);
    }
    out.starts_.push_back(position());
}

}  // namespace sentinela::ner
