#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "sentinela/detector.hpp"
#include "sentinela/types.hpp"

namespace sentinela {

struct ScanOptions {
    std::vector<EntityType> types{kPatternEntityTypes.begin(), kPatternEntityTypes.end()};
    float min_confidence = 0.5f;
};

// Em sobreposições vencem os detectores por padrão; depois, o trecho mais longo e o de maior confiança.
class Scanner {
public:
    explicit Scanner(const ScanOptions& options = {});
    Scanner(std::vector<std::unique_ptr<Detector>> detectors, float min_confidence);

    [[nodiscard]] std::vector<Match> scan(std::string_view text) const;

private:
    std::vector<std::unique_ptr<Detector>> detectors_;
    float min_confidence_;
};

}  // namespace sentinela
