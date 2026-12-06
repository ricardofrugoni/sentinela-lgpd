#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "proxy_server.hpp"
#include "sentinela/scanner.hpp"

namespace sentinela::proxy {

struct UsageError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct ProxyOptions {
    bool help = false;
    bool version = false;
    std::string listen_host = "127.0.0.1";
    int listen_port = 8787;
    bool allow_remote = false;
    std::optional<std::string> model_path;
    ScanOptions scan;
    ProxyConfig config;
};

[[nodiscard]] ProxyOptions parse_proxy_options(int argc, const char* const* argv);
[[nodiscard]] std::string_view proxy_usage() noexcept;

}  // namespace sentinela::proxy
