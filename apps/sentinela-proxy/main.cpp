#include <pthread.h>

#include <atomic>
#include <csignal>
#include <exception>
#include <iostream>
#include <memory>
#include <thread>

#include "proxy_options.hpp"
#include "proxy_server.hpp"
#include "sentinela/detector.hpp"
#include "sentinela/ner/model.hpp"
#include "sentinela/ner/ner_detector.hpp"

namespace {

using namespace sentinela;

std::shared_ptr<const Scanner> make_scanner(const proxy::ProxyOptions& options) {
    std::vector<EntityType> pattern_types;
    std::vector<EntityType> model_types;
    for (const EntityType type : options.scan.types) {
        (requires_model(type) ? model_types : pattern_types).push_back(type);
    }

    auto detectors = make_detectors(pattern_types);
    if (!model_types.empty()) {
        auto model = std::make_shared<const ner::Model>(ner::Model::load(*options.model_path));
        detectors.push_back(std::make_unique<ner::NerDetector>(std::move(model), std::move(model_types)));
    }
    return std::make_shared<const Scanner>(std::move(detectors), options.scan.min_confidence);
}

// SIGINT e SIGTERM ficam bloqueados em todas as threads; uma thread dedicada os espera e encerra o servidor.
sigset_t termination_signals() {
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    return signals;
}

int run(const proxy::ProxyOptions& options) {
    if (options.allow_remote) {
        std::cerr << "aviso: o proxy aceitará conexões de outras máquinas, sem autenticação própria\n";
    }
    const auto& upstream = options.config.upstream;
    if (!upstream.tls && !proxy::is_loopback(upstream.host)) {
        std::cerr << "aviso: o provedor usa http sem TLS; o texto anonimizado e as chaves de API trafegam em claro\n";
    }

    const sigset_t signals = termination_signals();
    pthread_sigmask(SIG_BLOCK, &signals, nullptr);

    proxy::ProxyServer server(options.config, make_scanner(options), std::cerr);
    const int port = server.bind(options.listen_host, options.listen_port);
    std::cerr << "sentinela-proxy ouvindo em http://" << options.listen_host << ':' << port << " -> "
              << upstream.origin << upstream.base_path << '\n';

    std::atomic<bool> signalled = false;
    std::thread waiter([&server, &signalled, signals] {
        int signal = 0;
        sigwait(&signals, &signal);
        signalled = true;
        server.stop();
    });
    server.serve();
    // Se o servidor parou por outro motivo, acorda a thread de espera.
    if (!signalled) pthread_kill(waiter.native_handle(), SIGTERM);
    waiter.join();
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const auto options = proxy::parse_proxy_options(argc, argv);
        if (options.help) {
            std::cout << proxy::proxy_usage();
            return 0;
        }
        if (options.version) {
            std::cout << "sentinela-proxy " << SENTINELA_VERSION << '\n';
            return 0;
        }
        return run(options);
    } catch (const proxy::UsageError& e) {
        std::cerr << "erro: " << e.what() << "\n\n" << proxy::proxy_usage();
    } catch (const std::exception& e) {
        std::cerr << "erro: " << e.what() << '\n';
    }
    return 2;
}
