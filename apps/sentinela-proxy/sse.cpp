#include "sse.hpp"

namespace sentinela::proxy {
namespace {

SseEvent parse_block(std::string_view block) {
    SseEvent event;
    bool has_data = false;
    while (!block.empty()) {
        const std::size_t newline = block.find('\n');
        const std::string_view line = block.substr(0, newline);
        block.remove_prefix(newline == std::string_view::npos ? block.size() : newline + 1);

        const std::size_t colon = line.find(':');
        const std::string_view field = line.substr(0, colon);
        std::string_view value = colon == std::string_view::npos ? std::string_view{} : line.substr(colon + 1);
        if (!value.empty() && value.front() == ' ') value.remove_prefix(1);

        if (field == "event") {
            event.name = value;
        } else if (field == "data") {
            if (has_data) event.data += '\n';
            event.data += value;
            has_data = true;
        } else {
            event.other_lines.emplace_back(line);
        }
    }
    return event;
}

}  // namespace

std::vector<SseEvent> SseParser::push(std::string_view bytes) {
    // O formato aceita CRLF; normalizar evita lidar com "\r" partido entre pedaços.
    for (const char c : bytes) {
        if (c != '\r') buffer_.push_back(c);
    }
    std::vector<SseEvent> events;
    std::size_t start = 0;
    for (std::size_t end = buffer_.find("\n\n"); end != std::string::npos; end = buffer_.find("\n\n", start)) {
        if (end > start) events.push_back(parse_block(std::string_view(buffer_).substr(start, end - start)));
        start = end + 2;
    }
    buffer_.erase(0, start);
    return events;
}

std::vector<SseEvent> SseParser::finish() {
    std::vector<SseEvent> events;
    const std::size_t first = buffer_.find_first_not_of('\n');
    if (first != std::string::npos) events.push_back(parse_block(std::string_view(buffer_).substr(first)));
    buffer_.clear();
    return events;
}

std::string format_event(const SseEvent& event) {
    std::string out;
    for (const auto& line : event.other_lines) out += line + '\n';
    if (!event.name.empty()) out += "event: " + event.name + '\n';
    std::string_view data = event.data;
    while (true) {
        const std::size_t newline = data.find('\n');
        out += "data: ";
        out += data.substr(0, newline);
        out += '\n';
        if (newline == std::string_view::npos) break;
        data.remove_prefix(newline + 1);
    }
    return out + '\n';
}

}  // namespace sentinela::proxy
