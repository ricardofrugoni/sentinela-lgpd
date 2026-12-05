#include "sentinela/scanner.hpp"

#include <algorithm>
#include <span>
#include <utility>

namespace sentinela {
namespace {

// Detectores com validação determinística (CPF, cartão...) prevalecem sobre o modelo estatístico.
bool higher_priority(const Match& a, const Match& b) noexcept {
    if (requires_model(a.type) != requires_model(b.type)) return !requires_model(a.type);
    if (a.length() != b.length()) return a.length() > b.length();
    if (a.confidence != b.confidence) return a.confidence > b.confidence;
    return a.begin < b.begin;
}

bool overlap(const Match& a, const Match& b) noexcept { return a.begin < b.end && b.begin < a.end; }

bool by_position(const Match& a, const Match& b) noexcept { return a.begin < b.begin; }

std::size_t overlapping_group_end(std::span<const Match> sorted, std::size_t first) noexcept {
    std::size_t group_end = sorted[first].end;
    std::size_t last = first + 1;
    while (last < sorted.size() && sorted[last].begin < group_end) {
        group_end = std::max(group_end, sorted[last].end);
        ++last;
    }
    return last;
}

void keep_best_of_group(std::span<const Match> group, std::vector<Match>& kept) {
    std::vector<Match> ranked(group.begin(), group.end());
    std::sort(ranked.begin(), ranked.end(), higher_priority);

    std::vector<Match> chosen;
    for (const Match& candidate : ranked) {
        const bool free = std::none_of(chosen.begin(), chosen.end(),
                                       [&](const Match& taken) { return overlap(taken, candidate); });
        if (free) chosen.push_back(candidate);
    }
    std::sort(chosen.begin(), chosen.end(), by_position);
    kept.insert(kept.end(), chosen.begin(), chosen.end());
}

// Candidatos de grupos diferentes nunca se sobrepõem, então a prioridade só precisa valer dentro de cada grupo.
std::vector<Match> resolve_overlaps(std::vector<Match> candidates) {
    std::sort(candidates.begin(), candidates.end(), by_position);

    std::vector<Match> kept;
    kept.reserve(candidates.size());
    std::size_t first = 0;
    while (first < candidates.size()) {
        const std::size_t last = overlapping_group_end(candidates, first);
        if (last - first == 1) {
            kept.push_back(candidates[first]);
        } else {
            keep_best_of_group(std::span(candidates).subspan(first, last - first), kept);
        }
        first = last;
    }
    return kept;
}

}  // namespace

Scanner::Scanner(const ScanOptions& options) : Scanner(make_detectors(options.types), options.min_confidence) {}

Scanner::Scanner(std::vector<std::unique_ptr<Detector>> detectors, float min_confidence)
    : detectors_(std::move(detectors)), min_confidence_(min_confidence) {}

std::vector<Match> Scanner::scan(std::string_view text) const {
    std::vector<Match> candidates;
    for (const auto& detector : detectors_) detector->scan(text, candidates);

    // Filtrar antes de resolver: um candidato descartado não pode esconder um válido.
    std::erase_if(candidates, [&](const Match& m) { return m.confidence < min_confidence_; });
    return resolve_overlaps(std::move(candidates));
}

}  // namespace sentinela
