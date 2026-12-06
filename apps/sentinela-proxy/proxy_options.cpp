#include "proxy_options.hpp"

#include <algorithm>
#include <charconv>
#include <vector>

namespace sentinela::proxy {
namespace {

constexpr std::string_view kUsage = R"(Uso: sentinela-proxy --upstream URL [opções]

Proxy local para APIs de LLM: anonimiza o texto das mensagens, repassa ao provedor e restaura os tokens
na resposta, inclusive em streaming. Basta apontar a base_url do SDK para o proxy.

Rotas: POST /v1/messages (Anthropic) e POST /v1/chat/completions (OpenAI). Outras rotas dão 404.

Opções:
  --upstream URL         provedor real, por exemplo https://api.anthropic.com ou https://api.openai.com
  --listen HOST:PORTA    endereço local (padrão: 127.0.0.1:8787)
  --allow-remote         permite ouvir fora do loopback (o proxy não autentica clientes)
  --model MODELO         ativa nome e endereço com o modelo treinado
  --types LISTA          tipos a detectar, separados por vírgula (padrão: todos os disponíveis)
  --min-confidence N     ignora detecções abaixo de N (padrão: 0.5)
  --audit-log ARQ        acrescenta uma linha JSON por requisição, com tipos e contagens, nunca valores
  --max-body-mb N        limite do corpo da requisição (padrão: 10)
  --timeout S            tempo máximo de espera pelo provedor, em segundos (padrão: 600)
  --ca-cert ARQ          certificados de CA adicionais para o provedor (PEM)
  --version              mostra a versão
  --help                 mostra esta ajuda

Conversas: requisições com o mesmo cabeçalho x-sentinela-session compartilham o mapa de tokens,
que fica só em memória. Sem o cabeçalho, cada requisição tem um mapa próprio.
)";

int parse_int(std::string_view text, int min, int max, const char* option) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value < min || value > max) {
        throw UsageError(std::string(option) + " fora do intervalo permitido");
    }
    return value;
}

float parse_confidence(std::string_view text) {
    float value = 0.0f;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value < 0.0f || value > 1.0f) {
        throw UsageError("--min-confidence deve ser um número entre 0 e 1");
    }
    return value;
}

void parse_listen(std::string_view text, ProxyOptions& options) {
    const std::size_t colon = text.rfind(':');
    if (colon == std::string_view::npos || colon == 0) throw UsageError("--listen espera HOST:PORTA");
    std::string_view host = text.substr(0, colon);
    if (host.starts_with('[') && host.ends_with(']')) host = host.substr(1, host.size() - 2);
    options.listen_host = std::string(host);
    options.listen_port = parse_int(text.substr(colon + 1), 0, 65535, "--listen");
}

bool is_loopback_listen(std::string_view host) {
    return host == "localhost" || host == "::1" || host.starts_with("127.");
}

}  // namespace

std::string_view proxy_usage() noexcept { return kUsage; }

ProxyOptions parse_proxy_options(int argc, const char* const* argv) {
    ProxyOptions options;
    bool types_given = false;
    std::optional<std::string> upstream;
    const std::vector<std::string_view> args(argv + 1, argv + argc);
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view arg = args[i];
        const auto value = [&]() -> std::string_view {
            if (i + 1 >= args.size()) throw UsageError(std::string(arg) + " precisa de um valor");
            return args[++i];
        };
        if (arg == "--help" || arg == "-h") {
            options.help = true;
        } else if (arg == "--version") {
            options.version = true;
        } else if (arg == "--upstream") {
            upstream = std::string(value());
        } else if (arg == "--listen") {
            parse_listen(value(), options);
        } else if (arg == "--allow-remote") {
            options.allow_remote = true;
        } else if (arg == "--model") {
            options.model_path = std::string(value());
        } else if (arg == "--types") {
            try {
                options.scan.types = parse_entity_type_list(value());
            } catch (const std::invalid_argument& e) {
                throw UsageError(std::string("--types: ") + e.what());
            }
            types_given = true;
        } else if (arg == "--min-confidence") {
            options.scan.min_confidence = parse_confidence(value());
        } else if (arg == "--audit-log") {
            options.config.audit_log_path = std::string(value());
        } else if (arg == "--max-body-mb") {
            const auto megabytes = static_cast<std::size_t>(parse_int(value(), 1, 1024, "--max-body-mb"));
            options.config.max_body_bytes = megabytes << 20;
        } else if (arg == "--timeout") {
            options.config.upstream.read_timeout_seconds = parse_int(value(), 1, 86400, "--timeout");
        } else if (arg == "--ca-cert") {
            options.config.upstream.ca_cert = std::string(value());
        } else {
            throw UsageError("opção desconhecida: " + std::string(arg));
        }
    }
    if (options.help || options.version) return options;

    if (!upstream) throw UsageError("informe o provedor com --upstream");
    const int timeout = options.config.upstream.read_timeout_seconds;
    const auto ca_cert = options.config.upstream.ca_cert;
    try {
        options.config.upstream = parse_upstream(*upstream);
    } catch (const std::invalid_argument& e) {
        throw UsageError(e.what());
    }
    options.config.upstream.read_timeout_seconds = timeout;
    options.config.upstream.ca_cert = ca_cert;

    if (!is_loopback_listen(options.listen_host) && !options.allow_remote) {
        throw UsageError("ouvir em " + options.listen_host +
                         " expõe o proxy na rede: use --allow-remote se for intencional");
    }
    const bool needs_model = std::any_of(options.scan.types.begin(), options.scan.types.end(), requires_model);
    if (needs_model && !options.model_path) throw UsageError("nome e endereco exigem --model");
    if (options.model_path && !types_given) {
        options.scan.types.insert(options.scan.types.end(), kModelEntityTypes.begin(), kModelEntityTypes.end());
    }
    return options;
}

}  // namespace sentinela::proxy
