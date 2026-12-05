#include "scan_report.hpp"

#include <cstdio>
#include <map>
#include <ostream>

#include "sentinela/masking.hpp"

namespace sentinela::cli {
namespace {

using Summary = std::map<std::string_view, std::size_t>;

bool is_utf8_continuation(unsigned char byte) noexcept { return (byte & 0xC0) == 0x80; }

Summary summarize(const std::vector<Finding>& findings) {
    Summary summary;
    for (const Finding& f : findings) ++summary[to_string(f.match.type)];
    return summary;
}

std::string format_confidence(float value) {
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%.2f", static_cast<double>(value));
    return buffer;
}

std::string pad(std::string text, std::size_t width) {
    if (text.size() < width) text.append(width - text.size(), ' ');
    return text;
}

void write_summary(std::ostream& out, const Summary& summary, std::string_view key_quote) {
    std::string_view separator;
    for (const auto& [type, count] : summary) {
        out << separator << key_quote << type << key_quote << ": " << count;
        separator = ", ";
    }
}

}  // namespace

std::vector<Finding> locate(std::string_view text, const std::vector<Match>& matches) {
    std::vector<Finding> findings;
    findings.reserve(matches.size());
    std::size_t line = 1;
    std::size_t column = 1;
    std::size_t offset = 0;
    for (const Match& match : matches) {
        for (; offset < match.begin; ++offset) {
            const auto byte = static_cast<unsigned char>(text[offset]);
            if (byte == '\n') {
                ++line;
                column = 1;
            } else if (!is_utf8_continuation(byte)) {
                ++column;
            }
        }
        findings.push_back({match, line, column, mask(match.type, text.substr(match.begin, match.length()))});
    }
    return findings;
}

void TextReport::write(std::ostream& out, const std::vector<Finding>& findings) const {
    if (findings.empty()) {
        out << "Nenhum dado pessoal encontrado.\n";
        return;
    }
    for (const Finding& f : findings) {
        out << pad(std::to_string(f.line) + ":" + std::to_string(f.column), 9)
            << pad(std::string(to_string(f.match.type)), 10) << format_confidence(f.match.confidence) << "  "
            << f.preview << '\n';
    }
    out << "\nTotal: " << findings.size() << " (";
    write_summary(out, summarize(findings), "");
    out << ")\n";
}

void JsonReport::write(std::ostream& out, const std::vector<Finding>& findings) const {
    out << "{\n  \"total\": " << findings.size() << ",\n  \"summary\": {";
    write_summary(out, summarize(findings), "\"");
    out << "},\n  \"findings\": [";
    std::string_view separator = "\n";
    for (const Finding& f : findings) {
        out << separator << "    {\"type\": \"" << to_string(f.match.type) << "\", \"line\": " << f.line
            << ", \"column\": " << f.column << ", \"begin\": " << f.match.begin << ", \"end\": " << f.match.end
            << ", \"confidence\": " << format_confidence(f.match.confidence) << '}';
        separator = ",\n";
    }
    out << (findings.empty() ? "]\n}\n" : "\n  ]\n}\n");
}

}  // namespace sentinela::cli
