#include "upstream.hpp"

#include <charconv>
#include <stdexcept>

namespace sentinela::proxy {

std::unique_ptr<httplib::Client> Upstream::make_client() const {
    auto client = std::make_unique<httplib::Client>(origin);
    client->set_connection_timeout(connect_timeout_seconds, 0);
    client->set_read_timeout(read_timeout_seconds, 0);
    client->set_write_timeout(read_timeout_seconds, 0);
    // Verificação de certificado sempre ligada: o proxy não oferece forma de desligá-la.
    client->enable_server_certificate_verification(true);
    if (ca_cert) client->set_ca_cert_path(*ca_cert);
    return client;
}

Upstream parse_upstream(std::string_view url) {
    Upstream upstream;
    if (url.starts_with("https://")) {
        upstream.tls = true;
        url.remove_prefix(8);
    } else if (url.starts_with("http://")) {
        url.remove_prefix(7);
    } else {
        throw std::invalid_argument("--upstream deve começar com https:// ou http://");
    }
    const std::size_t slash = url.find('/');
    const std::string_view authority = url.substr(0, slash);
    std::string_view path = slash == std::string_view::npos ? std::string_view{} : url.substr(slash);
    while (!path.empty() && path.back() == '/') path.remove_suffix(1);
    if (path.find_first_of("?#") != std::string_view::npos) {
        throw std::invalid_argument("--upstream não aceita query nem fragmento");
    }

    const bool ipv6 = authority.starts_with('[');
    const std::size_t host_end = ipv6 ? authority.find(']') + 1 : authority.rfind(':');
    upstream.host = std::string(authority.substr(0, host_end));
    if (host_end != std::string_view::npos && host_end < authority.size()) {
        const std::string_view port = authority.substr(host_end + 1);
        int value = 0;
        const auto [end, error] = std::from_chars(port.data(), port.data() + port.size(), value);
        if (error != std::errc{} || end != port.data() + port.size() || value <= 0 || value > 65535) {
            throw std::invalid_argument("--upstream com porta inválida");
        }
    }
    if (upstream.host.empty() || upstream.host == "[]") throw std::invalid_argument("--upstream sem host");

    upstream.origin = std::string(upstream.tls ? "https://" : "http://") + std::string(authority);
    upstream.base_path = std::string(path);
    return upstream;
}

bool is_loopback(std::string_view host) noexcept {
    return host == "localhost" || host == "[::1]" || host == "::1" || host.starts_with("127.");
}

UpstreamStream::UpstreamStream(std::unique_ptr<httplib::Client> client, httplib::Request request)
    : client_(std::move(client)), worker_(&UpstreamStream::run, this, std::move(request)) {}

UpstreamStream::~UpstreamStream() {
    cancel();
    worker_.join();
}

void UpstreamStream::run(httplib::Request request) {
    request.response_handler = [this](const httplib::Response& response) {
        const std::lock_guard lock(mutex_);
        status_ = response.status;
        headers_ = response.headers;
        responded_ = true;
        changed_.notify_all();
        return !cancelled_;
    };
    request.content_receiver = [this](const char* data, std::size_t size, std::size_t, std::size_t) {
        const std::lock_guard lock(mutex_);
        chunks_.emplace_back(data, size);
        changed_.notify_all();
        return !cancelled_;
    };
    const auto result = client_->send(request);
    const std::lock_guard lock(mutex_);
    if (!responded_) error_ = httplib::to_string(result.error());
    finished_ = true;
    changed_.notify_all();
}

bool UpstreamStream::wait_for_response() {
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [this] { return responded_ || finished_; });
    return responded_;
}

bool UpstreamStream::next(std::string& chunk) {
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [this] { return !chunks_.empty() || finished_; });
    if (chunks_.empty()) return false;
    chunk = std::move(chunks_.front());
    chunks_.pop_front();
    return true;
}

void UpstreamStream::cancel() {
    {
        const std::lock_guard lock(mutex_);
        if (finished_ || cancelled_) return;
        cancelled_ = true;
    }
    client_->stop();  // interrompe uma leitura bloqueada no socket
}

}  // namespace sentinela::proxy
