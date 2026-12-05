#pragma once

#include <string>
#include <vector>

#include "sentinela/types.hpp"

namespace sentinela::ner {

// Texto de uma linha com as entidades anotadas (offsets em bytes).
struct Example {
    std::string text;
    std::vector<Match> entities;
};

}  // namespace sentinela::ner
