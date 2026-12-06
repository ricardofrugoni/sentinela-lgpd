#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "sentinela/ner/example.hpp"
#include "sentinela/ner/model.hpp"

namespace sentinela::ner {

struct TrainOptions {
    std::size_t epochs = 6;
    float learning_rate = 0.2f;
    double identity_dropout = 0.5;
    unsigned hash_bits = 18;
    std::uint64_t seed = 42;
    std::vector<std::string> first_names{};  // léxico de prenomes, embutido no modelo
};

[[nodiscard]] Model train(const std::vector<Example>& examples, const TrainOptions& options = {});

}  // namespace sentinela::ner
