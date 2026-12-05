#pragma once

#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

#include "sentinela/types.hpp"

namespace sentinela::cli {

struct Finding {
    Match match;
    std::size_t line;
    std::size_t column;  // em caracteres, não em bytes
    std::string preview;
};

[[nodiscard]] std::vector<Finding> locate(std::string_view text, const std::vector<Match>& matches);

// O relatório nunca contém os valores: pode ir para logs e tickets.
class ReportWriter {
public:
    virtual ~ReportWriter() = default;
    virtual void write(std::ostream& out, const std::vector<Finding>& findings) const = 0;
};

class TextReport final : public ReportWriter {
public:
    void write(std::ostream& out, const std::vector<Finding>& findings) const override;
};

class JsonReport final : public ReportWriter {
public:
    void write(std::ostream& out, const std::vector<Finding>& findings) const override;
};

}  // namespace sentinela::cli
