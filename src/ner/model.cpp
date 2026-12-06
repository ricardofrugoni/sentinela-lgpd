#include "sentinela/ner/model.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>

#include "ner/decoder.hpp"
#include "ner/model_data.hpp"
#include "sentinela/ner/tokenizer.hpp"

namespace sentinela::ner {
namespace {

struct Line {
    std::string_view text;
    std::size_t offset;
};

std::vector<Line> split_lines(std::string_view text) {
    std::vector<Line> lines;
    std::size_t begin = 0;
    while (begin <= text.size()) {
        const std::size_t end = std::min(text.find('\n', begin), text.size());
        if (end > begin) lines.push_back({text.substr(begin, end - begin), begin});
        begin = end + 1;
    }
    return lines;
}

// Buffers reaproveitados entre linhas: textos de chat têm muitas linhas curtas.
struct Workspace {
    std::vector<Token> tokens;
    SentenceFeatures features;
    std::vector<LabelScores> logits;
    ViterbiWorkspace viterbi;
};

// Confiança da entidade: média, nos seus tokens, da probabilidade do rótulo escolhido.
// Calculada só para os tokens de entidade, que são poucos.
float mean_probability(const std::vector<LabelScores>& logits, const std::vector<Label>& labels, std::size_t first,
                       std::size_t last) {
    float sum = 0.0f;
    for (std::size_t t = first; t < last; ++t) sum += softmax(logits[t])[index_of(labels[t])];
    return sum / static_cast<float>(last - first);
}

void collect_spans(const Workspace& w, const std::vector<Label>& labels, std::size_t offset,
                   std::vector<Match>& out) {
    std::size_t t = 0;
    while (t < labels.size()) {
        const auto type = entity_of(labels[t]);
        if (!type || !is_begin(labels[t])) {
            ++t;
            continue;
        }
        std::size_t last = t + 1;
        while (last < labels.size() && labels[last] == inside_of(*type)) ++last;
        out.push_back({*type, offset + w.tokens[t].begin, offset + w.tokens[last - 1].end,
                       mean_probability(w.logits, labels, t, last)});
        t = last;
    }
}

}  // namespace

Model::Model(std::unique_ptr<ModelData> data) : data_(std::move(data)) {}
Model::~Model() = default;
Model::Model(Model&&) noexcept = default;
Model& Model::operator=(Model&&) noexcept = default;

std::vector<Match> Model::predict(std::string_view text) const {
    std::vector<Match> matches;
    Workspace w;
    for (const Line& line : split_lines(text)) {
        tokenize(line.text, w.tokens);
        data_->extractor().extract(line.text, w.tokens, w.features);
        w.logits.clear();
        for (std::size_t t = 0; t < w.features.size(); ++t) w.logits.push_back(data_->logits(w.features.all(t)));
        collect_spans(w, viterbi(w.logits, *data_, w.viterbi), line.offset, matches);
    }
    return matches;
}

void Model::quantize() { data_->quantize(); }

std::size_t Model::weight_bytes() const noexcept { return data_->weight_bytes(); }

void Model::save(const std::string& path) const {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) throw std::runtime_error("não foi possível gravar o modelo em " + path);
    data_->write(file);
}

Model Model::load(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("não foi possível abrir o modelo " + path);
    return Model(ModelData::read(file));
}

}  // namespace sentinela::ner
