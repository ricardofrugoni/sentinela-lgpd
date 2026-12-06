#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace sentinela::proxy {

// Um evento de Server-Sent Events. Linhas como "id:" e comentários são preservadas sem alteração.
struct SseEvent {
    std::string name;
    std::string data;
    std::vector<std::string> other_lines;
};

// Monta eventos a partir de bytes que chegam em pedaços arbitrários.
class SseParser {
public:
    [[nodiscard]] std::vector<SseEvent> push(std::string_view bytes);
    // Um evento final sem a linha em branco de encerramento, se houver.
    [[nodiscard]] std::vector<SseEvent> finish();

private:
    std::string buffer_;
};

[[nodiscard]] std::string format_event(const SseEvent& event);

}  // namespace sentinela::proxy
