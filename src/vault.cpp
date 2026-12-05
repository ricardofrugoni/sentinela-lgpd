#include "sentinela/vault.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>

#include "ascii.hpp"
#include "sentinela/json.hpp"
#include "utf8.hpp"

namespace sentinela {
namespace {

constexpr std::size_t kMaxTokenLength = 32;
constexpr std::size_t kMaxTokenNumberDigits = 9;

struct Token {
    EntityType type;
    std::size_t number;
};

std::size_t index_of(EntityType type) noexcept { return static_cast<std::size_t>(type); }

// "529.982.247-25" e "52998224725" ou "João Silva" e "JOÃO SILVA" representam o mesmo valor.
std::string identity_key(EntityType type, std::string_view original) {
    std::string significant;
    for (const char c : original) {
        if (type == EntityType::Email || utf8::is_word_char(c)) significant.push_back(c);
    }
    return std::string(to_string(type)) + ":" + utf8::to_lower(significant);
}

std::string format_token(EntityType type, std::size_t number) {
    return "[" + std::string(to_string(type)) + "_" + std::to_string(number) + "]";
}

std::optional<std::size_t> parse_number(std::string_view digits) noexcept {
    if (digits.empty() || digits.size() > kMaxTokenNumberDigits) return std::nullopt;
    std::size_t number = 0;
    for (const char c : digits) {
        if (!ascii::is_digit(c)) return std::nullopt;
        number = number * 10 + static_cast<std::size_t>(c - '0');
    }
    return number;
}

std::optional<Token> parse_token(std::string_view token) {
    if (token.size() < 5 || token.front() != '[' || token.back() != ']') return std::nullopt;
    const std::string_view inner = token.substr(1, token.size() - 2);
    const std::size_t underscore = inner.rfind('_');
    if (underscore == std::string_view::npos) return std::nullopt;

    const auto type = parse_entity_type(inner.substr(0, underscore));
    const auto number = parse_number(inner.substr(underscore + 1));
    if (!type || !number) return std::nullopt;
    return Token{*type, *number};
}

}  // namespace

void Vault::insert(EntityType type, std::string token, std::string original) {
    if (original_by_token_.contains(token)) return;
    token_by_key_.emplace(identity_key(type, original), token);
    original_by_token_.emplace(token, std::move(original));
    tokens_.push_back(std::move(token));
}

std::string Vault::tokenize(EntityType type, std::string_view original) {
    if (const auto it = token_by_key_.find(identity_key(type, original)); it != token_by_key_.end()) {
        return it->second;
    }
    std::string token = format_token(type, ++counters_[index_of(type)]);
    insert(type, token, std::string(original));
    return token;
}

std::string Vault::restore(std::string_view text) const {
    std::string restored;
    restored.reserve(text.size());
    std::size_t i = 0;
    while (i < text.size()) {
        const std::size_t close = text[i] == '[' ? text.substr(i, kMaxTokenLength).find(']') : std::string_view::npos;
        if (close != std::string_view::npos) {
            const auto it = original_by_token_.find(std::string(text.substr(i, close + 1)));
            if (it != original_by_token_.end()) {
                restored += it->second;
                i += close + 1;
                continue;
            }
        }
        restored.push_back(text[i++]);
    }
    return restored;
}

std::string Vault::to_json() const {
    std::string json = "{";
    std::string_view separator = "\n  \"";
    for (const std::string& token : tokens_) {
        json += separator;
        separator = ",\n  \"";
        json += json::escape(token);
        json += "\": \"";
        json += json::escape(original_by_token_.at(token));
        json += '"';
    }
    json += tokens_.empty() ? "}\n" : "\n}\n";
    return json;
}

Vault Vault::from_json(std::string_view json) {
    Vault vault;
    for (auto& [token, original] : json::parse_string_object(json)) {
        const auto parsed = parse_token(token);
        if (!parsed) throw std::runtime_error("token inválido no mapa: " + token);
        auto& counter = vault.counters_[index_of(parsed->type)];
        counter = std::max(counter, parsed->number);
        vault.insert(parsed->type, std::move(token), std::move(original));
    }
    return vault;
}

}  // namespace sentinela
