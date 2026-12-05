#include "sentinela/ner/model.hpp"

#include <algorithm>
#include <fstream>
#include <numeric>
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

float mean(const std::vector<float>& values, std::size_t first, std::size_t last) {
    const float sum = std::accumulate(values.begin() + static_cast<std::ptrdiff_t>(first),
                                      values.begin() + static_cast<std::ptrdiff_t>(last), 0.0f);
    return sum / static_cast<float>(last - first);
}

void collect_spans(const std::vector<Token>& tokens, const Decoded& decoded, std::size_t offset,
                   std::vector<Match>& out) {
    std::size_t t = 0;
    while (t < tokens.size()) {
        const auto type = entity_of(decoded.labels[t]);
        if (!type || !is_begin(decoded.labels[t])) {
            ++t;
            continue;
        }
        std::size_t last = t + 1;
        while (last < tokens.size() && decoded.labels[last] == inside_of(*type)) ++last;
        out.push_back({*type, offset + tokens[t].begin, offset + tokens[last - 1].end,
                       mean(decoded.confidences, t, last)});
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
    for (const Line& line : split_lines(text)) {
        const auto tokens = tokenize(line.text);
        const auto features = data_->extractor().extract(line.text, tokens);
        std::vector<LabelScores> probabilities;
        probabilities.reserve(features.size());
        for (const auto& token : features) probabilities.push_back(softmax(data_->logits(token.ids)));
        collect_spans(tokens, viterbi(probabilities, *data_), line.offset, matches);
    }
    return matches;
}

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
