#pragma once

#include <memory>
#include <vector>

#include "sentinela/detector.hpp"
#include "sentinela/ner/model.hpp"

namespace sentinela::ner {

class NerDetector final : public Detector {
public:
    NerDetector(std::shared_ptr<const Model> model, std::vector<EntityType> enabled_types);

    void scan(std::string_view text, std::vector<Match>& out) const override;

private:
    std::shared_ptr<const Model> model_;
    std::vector<EntityType> enabled_types_;
};

}  // namespace sentinela::ner
