#pragma once

#include <array>
#include <cstddef>
#include <fstream>
#include <mutex>
#include <string>
#include <string_view>

#include "sentinela/types.hpp"

namespace sentinela::proxy {

struct AuditEntry {
    std::string_view dialect;
    std::string_view path;
    int status = 0;
    bool streamed = false;
    long long duration_ms = 0;
    std::array<std::size_t, kEntityTypeCount> found{};
};

// Uma linha JSON por requisição, com tipos e contagens. Nunca valores, corpos, sessões ou cabeçalhos.
class AuditLog {
public:
    explicit AuditLog(const std::string& path);
    void record(const AuditEntry& entry);

private:
    std::mutex mutex_;
    std::ofstream file_;
};

}  // namespace sentinela::proxy
