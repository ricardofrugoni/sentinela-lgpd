#pragma once

#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

#include "httplib.h"

namespace sentinela::proxy {

// Provedor real: "https://api.anthropic.com" ou "http://127.0.0.1:9000/prefixo".
struct Upstream {
    std::string origin;     // esquema, host e porta, como o httplib::Client espera
    std::string base_path;  // prefixo opcional, sem barra no fim
    std::string host;
    bool tls = false;
    std::optional<std::string> ca_cert;
    int connect_timeout_seconds = 10;
    int read_timeout_seconds = 600;

    [[nodiscard]] std::unique_ptr<httplib::Client> make_client() const;
};

// Lança std::invalid_argument se a URL não for http(s)://host[:porta][/prefixo].
[[nodiscard]] Upstream parse_upstream(std::string_view url);
[[nodiscard]] bool is_loopback(std::string_view host) noexcept;

// Requisição em streaming ao provedor, executada numa thread própria: o status e os cabeçalhos ficam
// disponíveis antes do corpo, que chega em pedaços enquanto o cliente já recebe a resposta.
class UpstreamStream {
public:
    UpstreamStream(std::unique_ptr<httplib::Client> client, httplib::Request request);
    ~UpstreamStream();
    UpstreamStream(const UpstreamStream&) = delete;
    UpstreamStream& operator=(const UpstreamStream&) = delete;

    // false se a conexão falhou antes da resposta; error() diz o motivo.
    [[nodiscard]] bool wait_for_response();
    [[nodiscard]] int status() const noexcept { return status_; }
    [[nodiscard]] const httplib::Headers& headers() const noexcept { return headers_; }
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

    // Próximo pedaço do corpo; false quando o corpo terminou.
    [[nodiscard]] bool next(std::string& chunk);
    void cancel();

private:
    void run(httplib::Request request);

    std::unique_ptr<httplib::Client> client_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<std::string> chunks_;
    bool responded_ = false;
    bool finished_ = false;
    bool cancelled_ = false;
    int status_ = 0;
    httplib::Headers headers_;
    std::string error_;
    std::thread worker_;
};

}  // namespace sentinela::proxy
