#pragma once

#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <ostream>
#include <string>

#include "sentinela/scanner.hpp"
#include "sentinela/vault.hpp"
#include "upstream.hpp"

namespace sentinela::proxy {

class ApiDialect;
class AuditLog;
class SessionStore;

struct ProxyConfig {
    Upstream upstream;
    std::size_t max_body_bytes = 10 * 1024 * 1024;
    std::size_t max_sessions = 1000;
    std::optional<std::string> audit_log_path;
};

// Recebe requisições no formato da API do provedor, anonimiza o texto, repassa ao provedor
// e restaura os tokens na resposta, inclusive em streaming.
class ProxyServer {
public:
    ProxyServer(ProxyConfig config, std::shared_ptr<const Scanner> scanner, std::ostream& log);
    ~ProxyServer();
    ProxyServer(const ProxyServer&) = delete;
    ProxyServer& operator=(const ProxyServer&) = delete;

    // Porta 0 escolhe uma porta livre. Devolve a porta usada; lança se não conseguir.
    int bind(const std::string& host, int port);
    // Bloqueia até stop().
    void serve();
    void stop();
    void wait_until_ready() const;

private:
    void handle(const httplib::Request& request, httplib::Response& response);
    void forward_buffered(const httplib::Request& upstream_request, const ApiDialect& dialect, const Vault& vault,
                          httplib::Response& response);
    void forward_streamed(httplib::Request upstream_request, const ApiDialect& dialect,
                          std::shared_ptr<const Vault> vault, httplib::Response& response);
    void upstream_failed(httplib::Response& response, const std::string& reason);

    ProxyConfig config_;
    std::shared_ptr<const Scanner> scanner_;
    std::ostream& log_;
    std::mutex log_mutex_;
    std::unique_ptr<SessionStore> sessions_;
    std::unique_ptr<AuditLog> audit_;
    httplib::Server server_;
};

}  // namespace sentinela::proxy
