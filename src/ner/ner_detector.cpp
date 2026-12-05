#include "sentinela/ner/ner_detector.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace sentinela::ner {

NerDetector::NerDetector(std::shared_ptr<const Model> model, std::vector<EntityType> enabled_types)
    : model_(std::move(model)), enabled_types_(std::move(enabled_types)) {
    if (!model_) throw std::invalid_argument("NerDetector precisa de um modelo");
}

void NerDetector::scan(std::string_view text, std::vector<Match>& out) const {
    for (const Match& match : model_->predict(text)) {
        if (std::find(enabled_types_.begin(), enabled_types_.end(), match.type) != enabled_types_.end()) {
            out.push_back(match);
        }
    }
}

}  // namespace sentinela::ner
