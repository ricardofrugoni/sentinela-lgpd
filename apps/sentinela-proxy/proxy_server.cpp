#include "proxy_server.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <stdexcept>
#include <string_view>

#include "api_dialect.hpp"
#include "audit_log.hpp"
#include "sentinela/json.hpp"
#include "sentinela/redactor.hpp"
#include "session_store.hpp"
#include "sse.hpp"

namespace sentinela::proxy {
namespace {

constexpr std::string_view kSessionHeader = "x-sentinela-session";
constexpr int kBadGateway = 502;

// Cabeçalhos que descrevem a conexão ou o corpo original, não a mensagem: o proxy os refaz.
// Os pseudo-cabeçalhos REMOTE_ADDR etc. são acrescentados pelo próprio httplib.
constexpr std::array<std::string_view, 18> kNotForwarded = {
    "connection", "keep-alive",  "proxy-connection", "proxy-authenticate", "proxy-authorization", "te",
    "trailer",    "upgrade",     "transfer-encoding", "content-length",     "content-encoding",    "accept-encoding",
    "host",       "remote_addr", "remote_port",       "local_addr",         "local_port",          kSessionHeader};

std::string lower(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    return out;
}

bool forwarded(std::string_view name) {
    const std::string key = lower(name);
    return std::find(kNotForwarded.begin(), kNotForwarded.end(), key) == kNotForwarded.end();
}

// x-api-key e authorization passam sem alteração e nunca são registrados.
httplib::Headers request_headers_for_upstream(const httplib::Headers& incoming) {
    httplib::Headers headers;
    for (const auto& [name, value] : incoming) {
        if (forwarded(name) && lower(name) != "content-type") headers.emplace(name, value);
    }
    headers.emplace("Content-Type", "application/json");
    return headers;
}

void copy_response_headers(const httplib::Headers& from, httplib::Response& to) {
    for (const auto& [name, value] : from) {
        if (forwarded(name) && lower(name) != "content-type") to.headers.emplace(name, value);
    }
}

std::string header(const httplib::Headers& headers, const std::string& name) {
    const auto it = headers.find(name);
    return it == headers.end() ? std::string() : it->second;
}

void send_error(httplib::Response& response, int status, std::string_view message) {
    response.status = status;
    const json::Value error =
        json::object(json::member("type", "error"),
                     json::member("error", json::object(json::member("type", "sentinela_error"),
                                                        json::member("message", std::string(message)))));
    response.set_content(json::serialize(error), "application/json");
}

// Anonimiza cada trecho de texto com o Vault da conversa e conta o que encontrou, por tipo.
class TextAnonymizer {
public:
    TextAnonymizer(const Scanner& scanner, Vault& vault, std::array<std::size_t, kEntityTypeCount>& found)
        : scanner_(scanner), replacement_(vault), found_(found) {}

    std::string operator()(std::string_view text) {
        const auto matches = scanner_.scan(text);
        for (const auto& match : matches) ++found_[static_cast<std::size_t>(match.type)];
        return redact(text, matches, replacement_);
    }

private:
    const Scanner& scanner_;
    TokenReplacement replacement_;
    std::array<std::size_t, kEntityTypeCount>& found_;
};

std::string format_events(const std::vector<SseEvent>& events) {
    std::string out;
    for (const auto& event : events) out += format_event(event);
    return out;
}

std::string restore_events(std::vector<SseEvent> events, StreamRestoration& restoration) {
    std::string out;
    for (auto& event : events) out += format_events(restoration.process(std::move(event)));
    return out;
}

}  // namespace

ProxyServer::ProxyServer(ProxyConfig config, std::shared_ptr<const Scanner> scanner, std::ostream& log)
    : config_(std::move(config)),
      scanner_(std::move(scanner)),
      log_(log),
      sessions_(std::make_unique<SessionStore>(config_.max_sessions)) {
    if (config_.audit_log_path) audit_ = std::make_unique<AuditLog>(*config_.audit_log_path);

    server_.set_payload_max_length(config_.max_body_bytes);
    server_.set_write_timeout(config_.upstream.read_timeout_seconds, 0);
    const auto handler = [this](const httplib::Request& request, httplib::Response& response) {
        handle(request, response);
    };
    for (const char* path : {"/v1/messages", "/v1/messages/count_tokens", "/v1/chat/completions"}) {
        server_.Post(path, handler);
    }
    server_.set_error_handler([](const httplib::Request&, httplib::Response& response) {
        if (response.status == httplib::StatusCode::NotFound_404) {
            send_error(response, response.status,
                       "rota sem suporte no sentinela-proxy: use POST /v1/messages ou POST /v1/chat/completions");
        } else if (response.status == httplib::StatusCode::PayloadTooLarge_413) {
            send_error(response, response.status, "corpo acima do limite do sentinela-proxy (--max-body-mb)");
        }
    });
    server_.set_exception_handler([this](const httplib::Request&, httplib::Response& response, std::exception_ptr e) {
        std::string reason = "erro desconhecido";
        try {
            std::rethrow_exception(e);
        } catch (const std::exception& error) {
            reason = error.what();
        } catch (...) {
        }
        const std::lock_guard lock(log_mutex_);
        log_ << "sentinela-proxy: erro interno: " << reason << std::endl;
        send_error(response, httplib::StatusCode::InternalServerError_500, "erro interno do sentinela-proxy");
    });
}

ProxyServer::~ProxyServer() = default;

int ProxyServer::bind(const std::string& host, int port) {
    if (port == 0) port = server_.bind_to_any_port(host);
    else if (!server_.bind_to_port(host, port)) port = -1;
    if (port < 0) throw std::runtime_error("não foi possível ouvir em " + host);
    return port;
}

void ProxyServer::serve() { server_.listen_after_bind(); }
void ProxyServer::stop() { server_.stop(); }
void ProxyServer::wait_until_ready() const { server_.wait_until_ready(); }

void ProxyServer::handle(const httplib::Request& request, httplib::Response& response) {
    const auto started = std::chrono::steady_clock::now();
    const ApiDialect& dialect = *dialect_for_path(request.path);

    json::Value body;
    try {
        body = json::parse(request.body);
    } catch (const std::runtime_error&) {
        send_error(response, httplib::StatusCode::BadRequest_400, "corpo da requisição não é JSON válido");
        return;
    }
    if (!body.is_object()) {
        send_error(response, httplib::StatusCode::BadRequest_400, "corpo da requisição deve ser um objeto JSON");
        return;
    }

    AuditEntry entry{dialect.name(), request.path};
    entry.streamed = body.find("stream") != nullptr && body.find("stream")->is_true();

    std::shared_ptr<const Vault> vault;
    {
        const auto session = sessions_->acquire(request.get_header_value(std::string(kSessionHeader)));
        const std::lock_guard lock(session->mutex);
        TextAnonymizer anonymizer(*scanner_, session->vault, entry.found);
        dialect.anonymize_request(body, anonymizer);
        // Cópia: a resposta só contém tokens conhecidos agora, e outra requisição da sessão pode seguir.
        vault = std::make_shared<const Vault>(session->vault);
    }

    httplib::Request upstream_request;
    upstream_request.method = "POST";
    upstream_request.path = config_.upstream.base_path + (request.target.empty() ? request.path : request.target);
    upstream_request.headers = request_headers_for_upstream(request.headers);
    upstream_request.body = json::serialize(body);

    if (entry.streamed) {
        forward_streamed(std::move(upstream_request), dialect, std::move(vault), response);
    } else {
        forward_buffered(upstream_request, dialect, *vault, response);
    }

    entry.status = response.status;
    entry.duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now() - started).count();
    if (audit_) audit_->record(entry);
}

void ProxyServer::upstream_failed(httplib::Response& response, const std::string& reason) {
    {
        const std::lock_guard lock(log_mutex_);
        log_ << "sentinela-proxy: falha ao contatar o provedor: " << reason << std::endl;
    }
    send_error(response, kBadGateway, "falha ao contatar o provedor: " + reason);
}

void ProxyServer::forward_buffered(const httplib::Request& upstream_request, const ApiDialect& dialect,
                                   const Vault& vault, httplib::Response& response) {
    const auto result = config_.upstream.make_client()->send(upstream_request);
    if (!result) return upstream_failed(response, httplib::to_string(result.error()));

    response.status = result->status;
    copy_response_headers(result->headers, response);
    std::string content = result->body;
    try {
        json::Value value = json::parse(content);
        dialect.restore_response(value, [&](std::string_view text) { return vault.restore(text); });
        content = json::serialize(value);
    } catch (const std::runtime_error&) {
        // corpo que não é JSON (página de erro de um balanceador, por exemplo) segue como veio
    }
    const std::string content_type = header(result->headers, "Content-Type");
    response.set_content(std::move(content), content_type.empty() ? "application/json" : content_type);
}

void ProxyServer::forward_streamed(httplib::Request upstream_request, const ApiDialect& dialect,
                                   std::shared_ptr<const Vault> vault, httplib::Response& response) {
    auto stream = std::make_shared<UpstreamStream>(config_.upstream.make_client(), std::move(upstream_request));
    if (!stream->wait_for_response()) return upstream_failed(response, stream->error());

    response.status = stream->status();
    copy_response_headers(stream->headers(), response);
    std::string content_type = header(stream->headers(), "Content-Type");
    if (content_type.empty()) content_type = "text/event-stream";

    // Erros do provedor chegam como JSON comum mesmo em streaming: seguem sem transformação.
    std::shared_ptr<StreamRestoration> restoration;
    if (content_type.find("text/event-stream") != std::string::npos) restoration = dialect.restore_stream(vault);
    auto parser = std::make_shared<SseParser>();

    response.set_chunked_content_provider(content_type, [stream, restoration, parser](std::size_t,
                                                                                     httplib::DataSink& sink) {
        std::string chunk;
        if (stream->next(chunk)) {
            const std::string out = restoration ? restore_events(parser->push(chunk), *restoration) : chunk;
            if (!out.empty() && !sink.write(out.data(), out.size())) {
                stream->cancel();
                return false;
            }
            return true;
        }
        if (restoration) {
            const std::string out =
                restore_events(parser->finish(), *restoration) + format_events(restoration->finish());
            if (!out.empty()) sink.write(out.data(), out.size());
        }
        sink.done();
        return true;
    });
}

}  // namespace sentinela::proxy
