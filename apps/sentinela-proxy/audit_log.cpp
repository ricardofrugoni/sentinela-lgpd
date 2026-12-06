#include "audit_log.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <ctime>
#include <stdexcept>

#include "sentinela/json.hpp"

namespace sentinela::proxy {
namespace {

// Cria o arquivo com permissão 600 antes de abri-lo para acréscimo.
void create_private(const std::string& path) {
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
    if (fd < 0) throw std::runtime_error("não foi possível abrir o log de auditoria " + path);
    ::close(fd);
}

std::string utc_now() {
    const std::time_t now = std::time(nullptr);
    std::tm utc{};
    ::gmtime_r(&now, &utc);
    char buffer[32];
    const std::size_t size = std::strftime(buffer, sizeof buffer, "%Y-%m-%dT%H:%M:%SZ", &utc);
    return std::string(buffer, size);
}

}  // namespace

AuditLog::AuditLog(const std::string& path) {
    create_private(path);
    file_.open(path, std::ios::app);
    if (!file_) throw std::runtime_error("não foi possível abrir o log de auditoria " + path);
}

void AuditLog::record(const AuditEntry& entry) {
    std::string found;
    for (std::size_t i = 0; i < entry.found.size(); ++i) {
        if (entry.found[i] == 0) continue;
        if (!found.empty()) found += ',';
        found += '"' + std::string(to_string(static_cast<EntityType>(i))) + "\":" + std::to_string(entry.found[i]);
    }
    const std::string line = "{\"time\":\"" + utc_now() + "\",\"dialect\":\"" + std::string(entry.dialect) +
                             "\",\"path\":\"" + json::escape(entry.path) +
                             "\",\"status\":" + std::to_string(entry.status) +
                             ",\"stream\":" + (entry.streamed ? "true" : "false") +
                             ",\"duration_ms\":" + std::to_string(entry.duration_ms) + ",\"found\":{" + found + "}}\n";
    const std::lock_guard lock(mutex_);
    file_ << line << std::flush;
}

}  // namespace sentinela::proxy
