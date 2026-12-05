#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "sentinela/types.hpp"

namespace sentinela {

class Detector {
public:
    virtual ~Detector() = default;

    // Os matches de um mesmo detector nunca se sobrepõem.
    virtual void scan(std::string_view text, std::vector<Match>& out) const = 0;
};

[[nodiscard]] std::unique_ptr<Detector> make_detector(EntityType type);
[[nodiscard]] std::vector<std::unique_ptr<Detector>> make_detectors(const std::vector<EntityType>& types);

}  // namespace sentinela
