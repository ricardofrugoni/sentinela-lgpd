#pragma once

#include "sentinela/detector.hpp"

namespace sentinela::detail {

class CreditCardDetector final : public Detector {
public:
    void scan(std::string_view text, std::vector<Match>& out) const override;
};

}  // namespace sentinela::detail
