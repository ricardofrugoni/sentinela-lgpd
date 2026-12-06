#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "sentinela/json.hpp"
#include "sentinela/vault.hpp"
#include "sse.hpp"

namespace sentinela::proxy {

using TextTransform = std::function<std::string(std::string_view)>;

// Restaura os tokens de uma resposta em streaming, evento a evento.
class StreamRestoration {
public:
    virtual ~StreamRestoration() = default;
    // Devolve o evento transformado, precedido de eventos extras com texto que estava retido.
    [[nodiscard]] virtual std::vector<SseEvent> process(SseEvent event) = 0;
    // Texto ainda retido quando o fluxo termina sem os eventos de encerramento.
    [[nodiscard]] virtual std::vector<SseEvent> finish() = 0;
};

// Formato de API de um provedor: sabe quais campos do JSON são texto livre.
class ApiDialect {
public:
    virtual ~ApiDialect() = default;
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;
    virtual void anonymize_request(json::Value& body, const TextTransform& anonymize) const = 0;
    virtual void restore_response(json::Value& body, const TextTransform& restore) const = 0;
    [[nodiscard]] virtual std::unique_ptr<StreamRestoration> restore_stream(
        std::shared_ptr<const Vault> vault) const = 0;
};

// nullptr para rotas sem suporte: o proxy não repassa o que não sabe anonimizar.
[[nodiscard]] const ApiDialect* dialect_for_path(std::string_view path) noexcept;

}  // namespace sentinela::proxy
