#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "api_dialect.hpp"
#include "proxy_server.hpp"
#include "sentinela/detector.hpp"
#include "sentinela/json.hpp"
#include "sentinela/ner/model.hpp"
#include "sentinela/ner/ner_detector.hpp"
#include "sse.hpp"
#include "testing.hpp"
#include "upstream.hpp"

using namespace sentinela;
using namespace sentinela::proxy;
using json::Value;

namespace {

constexpr std::string_view kCpf = "529.982.247-25";
constexpr std::string_view kEmail = "maria.souza@exemplo.com.br";
constexpr std::string_view kName = "Maria Souza";
constexpr std::string_view kApiKey = "sk-teste-segredo-123";
const std::string kOriginal =
    "Olá, sou Maria Souza, meu CPF é 529.982.247-25 e meu e-mail é maria.souza@exemplo.com.br.";

bool contains(std::string_view haystack, std::string_view needle) {
    return haystack.find(needle) != std::string_view::npos;
}

// Cópias: string_at devolve uma visão que não pode sobreviver ao documento temporário.
std::string choice_field(const std::string& data, const char* part, const char* field) {
    const Value value = json::parse(data);
    return std::string(value.find("choices")->as_array()[0].find(part)->string_at(field));
}

std::string delta_text(const std::string& data) {
    const Value value = json::parse(data);
    return std::string(value.find("delta")->string_at("text"));
}

std::string header_value(const httplib::Headers& headers, const std::string& name) {
    const auto it = headers.find(name);
    return it == headers.end() ? std::string() : it->second;
}

// --- provedor falso -----------------------------------------------------------------------------

// Pedaços de 1 a 5 bytes, sem partir caracteres UTF-8: todo token chega quebrado em vários eventos.
std::vector<std::string> small_pieces(const std::string& text) {
    static constexpr std::size_t kSizes[] = {1, 2, 3, 5};
    std::vector<std::string> pieces;
    std::size_t pos = 0;
    for (std::size_t k = 0; pos < text.size(); ++k) {
        std::size_t end = std::min(text.size(), pos + kSizes[k % 4]);
        while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) ++end;
        pieces.push_back(text.substr(pos, end - pos));
        pos = end;
    }
    return pieces;
}

// Texto da última mensagem: string ou primeiro bloco de texto.
std::string last_message_text(const Value& body) {
    const Value& content = *body.find("messages")->as_array().back().find("content");
    if (content.is_string()) return content.as_string();
    return std::string(content.as_array().front().string_at("text"));
}

Value anthropic_delta(const std::string& piece) {
    return json::object(
        json::member("type", "content_block_delta"), json::member("index", Value::Number{"0"}),
        json::member("delta", json::object(json::member("type", "text_delta"), json::member("text", piece))));
}

std::string anthropic_sse(const std::string& text) {
    std::string out = "event: message_start\ndata: {\"type\":\"message_start\",\"message\":{\"id\":\"msg_1\"}}\n\n";
    out += "event: content_block_start\ndata: "
           "{\"type\":\"content_block_start\",\"index\":0,\"content_block\":{\"type\":\"text\",\"text\":\"\"}}\n\n";
    for (const auto& piece : small_pieces(text)) {
        const Value delta = anthropic_delta(piece);
        out += "event: content_block_delta\ndata: " + json::serialize(delta) + "\n\n";
    }
    out += "event: content_block_stop\ndata: {\"type\":\"content_block_stop\",\"index\":0}\n\n";
    return out + "event: message_stop\ndata: {\"type\":\"message_stop\"}\n\n";
}

std::string openai_sse(const std::string& text) {
    std::string out;
    for (const auto& piece : small_pieces(text)) {
        Value choice = json::object(json::member("index", Value::Number{"0"}),
                                    json::member("delta", json::object(json::member("content", piece))),
                                    json::member("finish_reason", nullptr));
        const Value chunk = json::object(json::member("id", "c1"), json::member("object", "chat.completion.chunk"),
                                         json::member("choices", json::array(std::move(choice))));
        out += "data: " + json::serialize(chunk) + "\n\n";
    }
    out += R"(data: {"id":"c1","object":"chat.completion.chunk","choices":[{"index":0,"delta":{},"finish_reason":"stop"}]})";
    return out + "\n\ndata: [DONE]\n\n";
}

// Responde ecoando o texto recebido: o cliente só recebe o original de volta se o proxy restaurar.
Value anthropic_reply(const std::string& text) {
    Value block = json::object(json::member("type", "text"), json::member("text", text));
    return json::object(json::member("type", "message"), json::member("content", json::array(std::move(block))));
}

Value openai_reply(const std::string& text) {
    Value message = json::object(json::member("role", "assistant"), json::member("content", text));
    Value choice = json::object(json::member("index", Value::Number{"0"}), json::member("message", std::move(message)));
    return json::object(json::member("object", "chat.completion"),
                        json::member("choices", json::array(std::move(choice))));
}

class FakeProvider {
public:
    FakeProvider() {
        const auto handler = [this](const httplib::Request& request, httplib::Response& response) {
            {
                const std::lock_guard lock(mutex_);
                bodies_.push_back(request.body);
                headers_ = request.headers;
            }
            const Value body = json::parse(request.body);
            const std::string text = last_message_text(body);
            const bool stream = body.find("stream") != nullptr && body.find("stream")->is_true();
            const bool anthropic = request.path == "/v1/messages";
            if (stream) {
                const std::string events = anthropic ? anthropic_sse(text) : openai_sse(text);
                response.set_chunked_content_provider("text/event-stream", [events](std::size_t, httplib::DataSink& sink) {
                    // Um evento por escrita, como um provedor real.
                    std::size_t pos = 0;
                    while (pos < events.size()) {
                        const std::size_t end = events.find("\n\n", pos) + 2;
                        sink.write(events.data() + pos, end - pos);
                        pos = end;
                    }
                    sink.done();
                    return true;
                });
                return;
            }
            const Value reply = anthropic ? anthropic_reply(text) : openai_reply(text);
            response.set_header("request-id", "req_123");
            response.set_content(json::serialize(reply), "application/json");
        };
        server_.Post("/v1/messages", handler);
        server_.Post("/v1/chat/completions", handler);
        port_ = server_.bind_to_any_port("127.0.0.1");
        thread_ = std::thread([this] { server_.listen_after_bind(); });
        server_.wait_until_ready();
    }
    ~FakeProvider() {
        server_.stop();
        thread_.join();
    }

    [[nodiscard]] std::string url() const { return "http://127.0.0.1:" + std::to_string(port_); }
    [[nodiscard]] std::vector<std::string> bodies() {
        const std::lock_guard lock(mutex_);
        return bodies_;
    }
    [[nodiscard]] httplib::Headers headers() {
        const std::lock_guard lock(mutex_);
        return headers_;
    }

private:
    httplib::Server server_;
    std::thread thread_;
    int port_ = 0;
    std::mutex mutex_;
    std::vector<std::string> bodies_;
    httplib::Headers headers_;
};

// --- proxy em execução --------------------------------------------------------------------------

std::shared_ptr<const Scanner> test_scanner() {
    auto detectors = make_detectors(std::vector<EntityType>(kPatternEntityTypes.begin(), kPatternEntityTypes.end()));
    const char* model_path = std::getenv("SENTINELA_TEST_MODEL");
    if (model_path != nullptr && std::filesystem::exists(model_path)) {
        auto model = std::make_shared<const ner::Model>(ner::Model::load(model_path));
        detectors.push_back(std::make_unique<ner::NerDetector>(
            std::move(model), std::vector<EntityType>(kModelEntityTypes.begin(), kModelEntityTypes.end())));
    }
    return std::make_shared<const Scanner>(std::move(detectors), 0.5f);
}

bool has_model() { return std::getenv("SENTINELA_TEST_MODEL") != nullptr; }

class RunningProxy {
public:
    explicit RunningProxy(ProxyConfig config) : server_(std::move(config), test_scanner(), log_) {
        port_ = server_.bind("127.0.0.1", 0);
        thread_ = std::thread([this] { server_.serve(); });
        server_.wait_until_ready();
    }
    ~RunningProxy() {
        server_.stop();
        thread_.join();
    }

    httplib::Result post(const std::string& path, const std::string& body, const httplib::Headers& extra = {}) {
        httplib::Client client("127.0.0.1", port_);
        client.set_read_timeout(10, 0);
        httplib::Headers headers{{"x-api-key", std::string(kApiKey)}, {"Authorization", "Bearer " + std::string(kApiKey)}};
        for (const auto& [name, value] : extra) headers.emplace(name, value);
        return client.Post(path, headers, body, "application/json");
    }

    [[nodiscard]] std::string log() const { return log_.str(); }

private:
    std::ostringstream log_;
    ProxyServer server_;
    std::thread thread_;
    int port_ = 0;
};

ProxyConfig config_for(const FakeProvider& provider) {
    ProxyConfig config;
    config.upstream = parse_upstream(provider.url());
    config.upstream.read_timeout_seconds = 10;
    return config;
}

std::string anthropic_request(const std::string& text, bool stream) {
    Value content = json::array(json::object(json::member("type", "text"), json::member("text", text)));
    Value message = json::object(json::member("role", "user"), json::member("content", std::move(content)));
    const Value body =
        json::object(json::member("model", "claude-teste"), json::member("max_tokens", Value::Number{"100"}),
                     json::member("system", "Atenda a cliente " + std::string(kName) + "."),
                     json::member("stream", stream), json::member("messages", json::array(std::move(message))));
    return json::serialize(body);
}

std::string openai_request(const std::string& text, bool stream) {
    Value messages = json::array(json::object(json::member("role", "system"), json::member("content", "Seja breve.")),
                                 json::object(json::member("role", "user"), json::member("content", text)));
    const Value body = json::object(json::member("model", "gpt-teste"), json::member("stream", stream),
                                    json::member("messages", std::move(messages)));
    return json::serialize(body);
}

void check_upstream_saw_no_personal_data(FakeProvider& provider) {
    const auto bodies = provider.bodies();
    CHECK(!bodies.empty());
    for (const auto& body : bodies) {
        CHECK(!contains(body, kCpf));
        CHECK(!contains(body, kEmail));
        if (has_model()) CHECK(!contains(body, kName));
        CHECK(contains(body, "[CPF_1]"));
    }
}

// Texto de uma resposta SSE, juntando os deltas.
std::string streamed_text(const std::string& sse, bool anthropic) {
    SseParser parser;
    auto events = parser.push(sse);
    std::string text;
    for (const auto& event : events) {
        if (event.data == "[DONE]") continue;
        const Value data = json::parse(event.data);
        if (anthropic && data.string_at("type") == "content_block_delta") {
            text += data.find("delta")->string_at("text");
        } else if (!anthropic) {
            const Value* delta = data.find("choices")->as_array().front().find("delta");
            text += delta->string_at("content");
        }
    }
    return text;
}

}  // namespace

// --- unidades -----------------------------------------------------------------------------------

TEST_CASE(sse_monta_eventos_partidos_e_preserva_campos) {
    SseParser parser;
    CHECK(parser.push("event: a\r\nda").empty());
    auto events = parser.push("ta: {\"x\":1}\r\n\r\n: comentário\nid: 7\ndata: um\ndata: dois\n\ndata:sem espaço");
    CHECK_EQ(events.size(), std::size_t{2});
    CHECK_EQ(events[0].name, "a");
    CHECK_EQ(events[0].data, "{\"x\":1}");
    CHECK_EQ(events[1].data, "um\ndois");
    CHECK_EQ(format_event(events[1]), ": comentário\nid: 7\ndata: um\ndata: dois\n\n");
    events = parser.finish();
    CHECK_EQ(events.size(), std::size_t{1});
    CHECK_EQ(events[0].data, "sem espaço");
}

TEST_CASE(dialeto_anthropic_anonimiza_so_texto) {
    Value body = json::parse(R"({"system":[{"type":"text","text":"s"}],"messages":[
        {"role":"user","content":"a"},
        {"role":"user","content":[{"type":"text","text":"b"},{"type":"image","source":{"data":"c"}},
                                  {"type":"tool_result","content":[{"type":"text","text":"d"}]}]},
        {"role":"assistant","content":[{"type":"thinking","thinking":"e","signature":"f"}]}]})");
    dialect_for_path("/v1/messages")->anonymize_request(body, [](std::string_view t) { return "<" + std::string(t) + ">"; });
    const std::string out = json::serialize(body);
    for (const char* expected : {"\"<s>\"", "\"<a>\"", "\"<b>\"", "\"c\"", "\"<d>\"", "\"e\"", "\"f\""}) {
        CHECK(contains(out, expected));
    }
}

TEST_CASE(dialeto_openai_anonimiza_partes_de_texto) {
    Value body = json::parse(R"({"messages":[{"role":"user","content":[{"type":"text","text":"a"},
        {"type":"image_url","image_url":{"url":"b"}}]},{"role":"assistant","content":null}]})");
    dialect_for_path("/v1/chat/completions")->anonymize_request(body, [](std::string_view t) { return "<" + std::string(t) + ">"; });
    const std::string out = json::serialize(body);
    CHECK(contains(out, "\"<a>\""));
    CHECK(contains(out, "\"b\""));
    CHECK(dialect_for_path("/v1/completions") == nullptr);
    CHECK(dialect_for_path("/v1/embeddings") == nullptr);
}

TEST_CASE(stream_anthropic_restaura_token_em_2_e_3_eventos) {
    auto vault = std::make_shared<Vault>();
    (void)vault->tokenize(EntityType::Cpf, kCpf);
    for (const std::vector<std::string>& pieces : {std::vector<std::string>{"CPF [CP", "F_1]."},
                                                   std::vector<std::string>{"CPF [", "CPF", "_1]"}}) {
        auto restoration = dialect_for_path("/v1/messages")->restore_stream(vault);
        std::string text;
        for (const auto& piece : pieces) {
            const Value data = anthropic_delta(piece);
            for (const auto& event : restoration->process({"content_block_delta", json::serialize(data), {}})) {
                text += delta_text(event.data);
            }
        }
        // O fim do bloco libera o que estava retido num delta extra, antes do content_block_stop.
        const auto last = restoration->process({"content_block_stop", R"({"type":"content_block_stop","index":0})", {}});
        CHECK_EQ(last.size(), std::size_t{pieces.size() == 2 ? 1u : 2u});
        for (const auto& event : last) {
            if (event.name == "content_block_delta") text += delta_text(event.data);
        }
        CHECK_EQ(last.back().name, "content_block_stop");
        CHECK_EQ(text, pieces.size() == 2 ? "CPF 529.982.247-25." : "CPF 529.982.247-25");
    }
}

TEST_CASE(stream_openai_libera_texto_retido_no_fim) {
    auto vault = std::make_shared<Vault>();
    (void)vault->tokenize(EntityType::Email, kEmail);
    auto restoration = dialect_for_path("/v1/chat/completions")->restore_stream(vault);
    auto out = restoration->process({{}, R"({"id":"x","choices":[{"index":0,"delta":{"content":"para EMAIL"},"finish_reason":null}]})", {}});
    CHECK_EQ(choice_field(out[0].data, "delta", "content"), "para ");
    out = restoration->process({{}, R"({"id":"x","choices":[{"index":0,"delta":{"content":"_1"},"finish_reason":"stop"}]})", {}});
    CHECK_EQ(choice_field(out[0].data, "delta", "content"), kEmail);

    // Sem finish_reason, o [DONE] libera o texto num chunk extra.
    restoration = dialect_for_path("/v1/chat/completions")->restore_stream(vault);
    (void)restoration->process({{}, R"({"id":"y","choices":[{"index":0,"delta":{"content":"EMAIL_1"},"finish_reason":null}]})", {}});
    out = restoration->process({{}, "[DONE]", {}});
    CHECK_EQ(out.size(), std::size_t{2});
    CHECK_EQ(choice_field(out[0].data, "delta", "content"), kEmail);
    const Value extra_chunk = json::parse(out[0].data);
    CHECK_EQ(extra_chunk.string_at("id"), "y");
    CHECK_EQ(out[1].data, "[DONE]");
}

TEST_CASE(upstream_aceita_so_urls_http) {
    const Upstream a = parse_upstream("https://api.anthropic.com/");
    CHECK_EQ(a.origin, "https://api.anthropic.com");
    CHECK_EQ(a.base_path, "");
    CHECK(a.tls);
    const Upstream b = parse_upstream("http://127.0.0.1:9000/proxy/v0");
    CHECK_EQ(b.host, "127.0.0.1");
    CHECK_EQ(b.base_path, "/proxy/v0");
    CHECK(is_loopback(b.host));
    CHECK(!is_loopback(a.host));
    for (const char* bad : {"ftp://x", "api.openai.com", "https://", "https://x:0", "https://x:99999", "https://x/?a=1"}) {
        CHECK_THROWS(parse_upstream(bad));
    }
}

// --- ponta a ponta ------------------------------------------------------------------------------

TEST_CASE(proxy_anthropic_json_anonimiza_e_restaura) {
    FakeProvider provider;
    RunningProxy proxy(config_for(provider));
    const auto result = proxy.post("/v1/messages", anthropic_request(kOriginal, false),
                                   {{"anthropic-version", "2023-06-01"}, {"x-sentinela-session", "conversa-1"}});
    CHECK(result && result->status == 200);
    if (!result) return;
    check_upstream_saw_no_personal_data(provider);

    const auto upstream_headers = provider.headers();
    CHECK_EQ(header_value(upstream_headers, "x-api-key"), std::string(kApiKey));
    CHECK_EQ(header_value(upstream_headers, "anthropic-version"), "2023-06-01");
    CHECK(upstream_headers.find("x-sentinela-session") == upstream_headers.end());
    CHECK_EQ(result->get_header_value("request-id"), "req_123");

    const Value reply = json::parse(result->body);
    CHECK_EQ(std::string(reply.find("content")->as_array()[0].string_at("text")), kOriginal);
}

TEST_CASE(proxy_anthropic_sse_restaura_tokens_quebrados) {
    FakeProvider provider;
    RunningProxy proxy(config_for(provider));
    const auto result = proxy.post("/v1/messages", anthropic_request(kOriginal, true));
    CHECK(result && result->status == 200);
    if (!result) return;
    check_upstream_saw_no_personal_data(provider);
    CHECK(contains(result->get_header_value("Content-Type"), "text/event-stream"));
    CHECK_EQ(streamed_text(result->body, true), kOriginal);
    CHECK(contains(result->body, "event: message_stop"));
}

TEST_CASE(proxy_openai_json_e_sse) {
    FakeProvider provider;
    RunningProxy proxy(config_for(provider));
    auto result = proxy.post("/v1/chat/completions", openai_request(kOriginal, false));
    CHECK(result && result->status == 200);
    if (!result) return;
    CHECK_EQ(choice_field(result->body, "message", "content"), kOriginal);
    CHECK_EQ(header_value(provider.headers(), "Authorization"), "Bearer " + std::string(kApiKey));

    result = proxy.post("/v1/chat/completions", openai_request(kOriginal, true));
    CHECK(result && result->status == 200);
    if (!result) return;
    CHECK_EQ(streamed_text(result->body, false), kOriginal);
    CHECK(contains(result->body, "data: [DONE]"));
    check_upstream_saw_no_personal_data(provider);
}

TEST_CASE(proxy_sessao_mantem_os_tokens_entre_requisicoes) {
    FakeProvider provider;
    RunningProxy proxy(config_for(provider));
    const httplib::Headers session{{"x-sentinela-session", "abc"}};
    (void)proxy.post("/v1/chat/completions", openai_request("CPF 529.982.247-25", false), session);
    (void)proxy.post("/v1/chat/completions", openai_request("outro CPF 111.444.777-35 e 529.982.247-25", false), session);
    (void)proxy.post("/v1/chat/completions", openai_request("sem sessão: 111.444.777-35", false));
    const auto bodies = provider.bodies();
    CHECK_EQ(bodies.size(), std::size_t{3});
    if (bodies.size() != 3) return;
    CHECK(contains(bodies[1], "outro CPF [CPF_2] e [CPF_1]"));
    CHECK(contains(bodies[2], "sem sessão: [CPF_1]"));
}

TEST_CASE(proxy_recusa_rota_sem_suporte_corpo_invalido_e_grande) {
    FakeProvider provider;
    ProxyConfig config = config_for(provider);
    config.max_body_bytes = 4096;
    RunningProxy proxy(config);
    auto result = proxy.post("/v1/completions", R"({"prompt":"CPF 529.982.247-25"})");
    CHECK(result && result->status == 404 && contains(result->body, "rota sem suporte"));
    result = proxy.post("/v1/messages", "{não é json");
    CHECK(result && result->status == 400);
    result = proxy.post("/v1/messages", anthropic_request(std::string(5000, 'x'), false));
    CHECK(result && result->status == 413);
    CHECK(provider.bodies().empty());
}

TEST_CASE(proxy_provedor_fora_do_ar_da_502) {
    ProxyConfig config;
    config.upstream = parse_upstream("http://127.0.0.1:1");
    config.upstream.connect_timeout_seconds = 2;
    RunningProxy proxy(config);
    auto result = proxy.post("/v1/messages", anthropic_request(kOriginal, false));
    CHECK(result && result->status == 502);
    result = proxy.post("/v1/messages", anthropic_request(kOriginal, true));
    CHECK(result && result->status == 502);
    CHECK(contains(proxy.log(), "falha ao contatar o provedor"));
    CHECK(!contains(proxy.log(), kApiKey));
}

TEST_CASE(proxy_log_de_auditoria_tem_so_tipos_e_contagens) {
    const auto path = std::filesystem::temp_directory_path() / "sentinela-proxy-auditoria.jsonl";
    std::filesystem::remove(path);
    {
        FakeProvider provider;
        ProxyConfig config = config_for(provider);
        config.audit_log_path = path.string();
        RunningProxy proxy(config);
        (void)proxy.post("/v1/messages", anthropic_request(kOriginal, false), {{"x-sentinela-session", "sessao-secreta"}});
        (void)proxy.post("/v1/messages", anthropic_request(kOriginal, true));
        CHECK(!contains(proxy.log(), kApiKey));
    }
    std::ifstream file(path);
    const std::string audit((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    CHECK(contains(audit, "\"CPF\":1"));
    CHECK(contains(audit, "\"EMAIL\":1"));
    CHECK(contains(audit, "\"stream\":true"));
    for (const std::string_view secret : {kCpf, kEmail, kApiKey, std::string_view("sessao-secreta"),
                                          std::string_view("Bearer")}) {
        CHECK(!contains(audit, secret));
    }
    const auto perms = std::filesystem::status(path).permissions();
    CHECK((perms & std::filesystem::perms::group_all) == std::filesystem::perms::none);
    CHECK((perms & std::filesystem::perms::others_all) == std::filesystem::perms::none);
    std::filesystem::remove(path);
}
