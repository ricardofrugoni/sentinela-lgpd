#include "sentinela/ner/evaluation.hpp"

#include <algorithm>

namespace sentinela::ner {
namespace {

double ratio(std::size_t numerator, std::size_t denominator) noexcept {
    return denominator == 0 ? 0.0 : static_cast<double>(numerator) / static_cast<double>(denominator);
}

bool same_span(const Match& a, const Match& b) noexcept {
    return a.type == b.type && a.begin == b.begin && a.end == b.end;
}

bool contains_span(const std::vector<Match>& spans, const Match& span) {
    return std::any_of(spans.begin(), spans.end(), [&](const Match& other) { return same_span(other, span); });
}

}  // namespace

double Scores::precision() const noexcept { return ratio(true_positives, true_positives + false_positives); }
double Scores::recall() const noexcept { return ratio(true_positives, true_positives + false_negatives); }

double Scores::f1() const noexcept {
    const double p = precision();
    const double r = recall();
    return p + r == 0.0 ? 0.0 : 2.0 * p * r / (p + r);
}

Evaluation evaluate(const Model& model, const std::vector<Example>& examples) {
    Evaluation evaluation;
    for (const Example& example : examples) {
        const auto predicted = model.predict(example.text);
        for (const Match& span : predicted) {
            auto& scores = evaluation.of(span.type);
            ++(contains_span(example.entities, span) ? scores.true_positives : scores.false_positives);
        }
        for (const Match& span : example.entities) {
            if (!contains_span(predicted, span)) ++evaluation.of(span.type).false_negatives;
        }
    }
    return evaluation;
}

}  // namespace sentinela::ner
