#include "sentinela/vault.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>

#include "ascii.hpp"
#include "sentinela/json.hpp"
#include "token_syntax.hpp"
#include "utf8.hpp"

namespace sentinela {
namespace {

std::size_t index_of(EntityType type) noexcept { return static_cast<std::size_t>(type); }

// "529.982.247-25" e "52998224725" ou "João Silva" e "JOÃO SILVA" representam o mesmo valor.
std::string identity_key(EntityType type, std::string_view original) {
    std::string significant;
    for (const char c : original) {
        if (type == EntityType::Email || utf8::is_word_char(c)) significant.push_back(c);
    }
    return std::string(to_string(type)) + ":" + utf8::to_lower(significant);
}

// No mapa, o token ocupa a chave inteira e tem colchetes; a gravação usa sempre a forma canônica.
std::optional<TokenRef> parse_map_token(std::string_view token) noexcept {
    std::size_t consumed = 0;
    if (token.empty() || token.front() != '[') return std::nullopt;
    const auto parsed = parse_token_at(token, 0, consumed);
    if (!parsed || consumed != token.size()) return std::nullopt;
    return parsed;
}

// Um token sem colchetes nunca começa no meio de uma palavra: pular a palavra inteira evita reanalisá-la.
std::size_t skip_word(std::string_view text, std::size_t pos) noexcept {
    while (pos < text.size() && (utf8::is_word_char(text[pos]) || text[pos] == '_')) ++pos;
    return pos;
}

void note_unknown(RestoreReport* report, std::string_view token) {
    if (report == nullptr) return;
    auto& unknown = report->unknown_tokens;
    if (std::find(unknown.begin(), unknown.end(), token) == unknown.end()) unknown.emplace_back(token);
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
    std::string token = format_token({type, ++counters_[index_of(type)]});
    insert(type, token, std::string(original));
    return token;
}

std::string Vault::restore(std::string_view text, RestoreReport* report) const {
    std::string restored;
    restored.reserve(text.size());
    std::size_t copied = 0;
    std::size_t i = 0;
    while (i < text.size()) {
        std::size_t consumed = 0;
        const bool candidate = text[i] == '[' || ascii::is_alpha(text[i]);
        const auto token = candidate ? parse_token_at(text, i, consumed) : std::nullopt;
        if (!token) {
            i = ascii::is_alpha(text[i]) ? skip_word(text, i) : i + 1;
            continue;
        }
        if (const auto it = original_by_token_.find(format_token(*token)); it != original_by_token_.end()) {
            restored.append(text.substr(copied, i - copied));
            restored += it->second;
            copied = i + consumed;
        } else {
            note_unknown(report, text.substr(i, consumed));
        }
        i += consumed;
    }
    restored.append(text.substr(copied));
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
        const auto parsed = parse_map_token(token);
        if (!parsed) throw std::runtime_error("token inválido no mapa: " + token);
        auto& counter = vault.counters_[index_of(parsed->type)];
        counter = std::max(counter, parsed->number);
        vault.insert(parsed->type, format_token(*parsed), std::move(original));
    }
    return vault;
}

}  // namespace sentinela
