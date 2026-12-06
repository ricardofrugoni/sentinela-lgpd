#pragma once

#include <cstddef>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

#include "sentinela/vault.hpp"

namespace sentinela::proxy {

struct Session {
    std::mutex mutex;
    Vault vault;
};

// Vaults em memória, um por conversa (cabeçalho x-sentinela-session). Nada vai para o disco.
class SessionStore {
public:
    explicit SessionStore(std::size_t max_sessions) : max_sessions_(max_sessions) {}

    // Sem identificador, cada requisição recebe um Vault próprio que não é guardado.
    // Acima do limite, a sessão mais antiga é descartada.
    [[nodiscard]] std::shared_ptr<Session> acquire(const std::string& id);

private:
    std::size_t max_sessions_;
    std::mutex mutex_;
    std::unordered_map<std::string, std::shared_ptr<Session>> sessions_;
    std::deque<std::string> creation_order_;
};

}  // namespace sentinela::proxy
