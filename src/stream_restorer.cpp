#include "sentinela/stream_restorer.hpp"

#include "utf8.hpp"

namespace sentinela {
namespace {

// Um token entre colchetes com espaços internos cabe nisso; além, o "[" não abre um token.
constexpr std::size_t kMaxBracketedSpan = 64;
// Texto sem nenhum ponto de corte seguro (uma palavra enorme) não fica retido além disso.
constexpr std::size_t kMaxRetained = 4096;

// Caracteres que podem fazer parte de um token: cortar logo depois de um deles pode partir um token.
constexpr bool may_continue_token(char c) noexcept {
    return utf8::is_word_char(c) || c == '_' || c == '-' || c == '[' || c == ']';
}

// Início de um "[" ainda aberto e recente o bastante para ser um token em formação.
std::size_t open_bracket_before(std::string_view text, std::size_t cut) noexcept {
    const std::size_t floor = cut > kMaxBracketedSpan ? cut - kMaxBracketedSpan : 0;
    for (std::size_t i = cut; i > floor; --i) {
        if (text[i - 1] == ']') return cut;
        if (text[i - 1] == '[') return i - 1;
    }
    return cut;
}

// Maior posição c em que nenhum token pode atravessar o corte: o caractere anterior não pertence
// ao alfabeto dos tokens (um espaço só serve fora de colchetes abertos).
std::size_t safe_cut(std::string_view text) noexcept {
    std::size_t cut = text.size();
    while (cut > 0 && may_continue_token(text[cut - 1])) --cut;
    cut = open_bracket_before(text, cut);
    if (text.size() - cut > kMaxRetained) cut = text.size() - kMaxBracketedSpan;
    return cut;
}

}  // namespace

std::string StreamRestorer::push(std::string_view chunk) {
    pending_.append(chunk);
    const std::size_t cut = safe_cut(pending_);
    if (cut == 0) return {};
    std::string restored = vault_.restore(std::string_view(pending_).substr(0, cut), report_);
    pending_.erase(0, cut);
    return restored;
}

std::string StreamRestorer::finish() {
    std::string restored = vault_.restore(pending_, report_);
    pending_.clear();
    return restored;
}

}  // namespace sentinela
