#include "api_dialect.hpp"

#include <map>
#include <optional>
#include <utility>

#include "sentinela/stream_restorer.hpp"

namespace sentinela::proxy {
namespace {

using json::Value;

void transform_string(Value* value, const TextTransform& transform) {
    if (value != nullptr && value->is_string()) *value = transform(value->as_string());
}

// Restaurações por bloco (Anthropic) ou por escolha (OpenAI), identificadas pelo campo "index".
class Restorers {
public:
    explicit Restorers(std::shared_ptr<const Vault> vault) : vault_(std::move(vault)) {}

    StreamRestorer& at(const std::string& index) { return by_index_.try_emplace(index, *vault_).first->second; }

    std::string finish(const std::string& index) {
        const auto it = by_index_.find(index);
        if (it == by_index_.end()) return {};
        std::string tail = it->second.finish();
        by_index_.erase(it);
        return tail;
    }

    // Texto retido de todos os índices, na ordem dos índices.
    std::vector<std::pair<std::string, std::string>> finish_all() {
        std::vector<std::pair<std::string, std::string>> tails;
        for (auto& [index, restorer] : by_index_) {
            if (std::string tail = restorer.finish(); !tail.empty()) tails.emplace_back(index, std::move(tail));
        }
        by_index_.clear();
        return tails;
    }

private:
    std::shared_ptr<const Vault> vault_;
    std::map<std::string, StreamRestorer> by_index_;
};

std::string index_of(const Value& value) {
    const Value* index = value.find("index");
    return index == nullptr ? "0" : json::serialize(*index);
}

std::optional<Value> parse_event_data(const SseEvent& event) {
    try {
        return json::parse(event.data);
    } catch (const std::runtime_error&) {
        return std::nullopt;  // dados que não são JSON seguem sem alteração
    }
}

// --- Anthropic Messages -------------------------------------------------------------------------

// Conteúdo: string ou lista de blocos. Blocos de imagem, tool_use e thinking ficam intactos
// (thinking é assinado pelo provedor e não pode mudar).
void transform_anthropic_content(Value* content, const TextTransform& transform) {
    if (content == nullptr) return;
    if (content->is_string()) {
        *content = transform(content->as_string());
        return;
    }
    if (!content->is_array()) return;
    for (Value& block : content->as_array()) {
        const std::string_view type = block.string_at("type");
        if (type == "text") transform_string(block.find("text"), transform);
        if (type == "tool_result") transform_anthropic_content(block.find("content"), transform);
    }
}

class AnthropicStream final : public StreamRestoration {
public:
    explicit AnthropicStream(std::shared_ptr<const Vault> vault) : restorers_(std::move(vault)) {}

    std::vector<SseEvent> process(SseEvent event) override {
        auto data = parse_event_data(event);
        if (!data) return {std::move(event)};
        const std::string_view type = data->string_at("type");
        const std::string index = index_of(*data);
        std::vector<SseEvent> out;

        if (type == "content_block_start") {
            Value* block = data->find("content_block");
            if (block == nullptr || block->string_at("type") != "text") return {std::move(event)};
            transform_string(block->find("text"), [&](std::string_view t) { return restorers_.at(index).push(t); });
        } else if (type == "content_block_delta") {
            Value* delta = data->find("delta");
            if (delta == nullptr || delta->string_at("type") != "text_delta") return {std::move(event)};
            transform_string(delta->find("text"), [&](std::string_view t) { return restorers_.at(index).push(t); });
        } else if (type == "content_block_stop") {
            if (std::string tail = restorers_.finish(index); !tail.empty()) out.push_back(text_delta(index, tail));
            out.push_back(std::move(event));
            return out;
        } else {
            return {std::move(event)};
        }
        event.data = json::serialize(*data);
        out.push_back(std::move(event));
        return out;
    }

    std::vector<SseEvent> finish() override {
        std::vector<SseEvent> out;
        for (auto& [index, tail] : restorers_.finish_all()) out.push_back(text_delta(index, tail));
        return out;
    }

private:
    static SseEvent text_delta(const std::string& index, std::string text) {
        Value delta = json::object(json::member("type", "text_delta"), json::member("text", std::move(text)));
        const Value data =
            json::object(json::member("type", "content_block_delta"), json::member("index", Value::Number{index}),
                         json::member("delta", std::move(delta)));
        return {"content_block_delta", json::serialize(data), {}};
    }

    Restorers restorers_;
};

class AnthropicDialect final : public ApiDialect {
public:
    std::string_view name() const noexcept override { return "anthropic"; }

    void anonymize_request(Value& body, const TextTransform& anonymize) const override {
        transform_anthropic_content(body.find("system"), anonymize);
        if (Value* messages = body.find("messages"); messages != nullptr && messages->is_array()) {
            for (Value& message : messages->as_array()) transform_anthropic_content(message.find("content"), anonymize);
        }
    }

    void restore_response(Value& body, const TextTransform& restore) const override {
        if (Value* content = body.find("content"); content != nullptr && content->is_array()) {
            for (Value& block : content->as_array()) {
                if (block.string_at("type") == "text") transform_string(block.find("text"), restore);
            }
        }
    }

    std::unique_ptr<StreamRestoration> restore_stream(std::shared_ptr<const Vault> vault) const override {
        return std::make_unique<AnthropicStream>(std::move(vault));
    }
};

// --- OpenAI Chat Completions --------------------------------------------------------------------

void transform_openai_content(Value* content, const TextTransform& transform) {
    if (content == nullptr) return;
    if (content->is_string()) {
        *content = transform(content->as_string());
        return;
    }
    if (!content->is_array()) return;
    for (Value& part : content->as_array()) {
        if (part.string_at("type") == "text") transform_string(part.find("text"), transform);
    }
}

class OpenAiStream final : public StreamRestoration {
public:
    explicit OpenAiStream(std::shared_ptr<const Vault> vault) : restorers_(std::move(vault)) {}

    std::vector<SseEvent> process(SseEvent event) override {
        if (event.data == "[DONE]") {
            std::vector<SseEvent> out = finish();
            out.push_back(std::move(event));
            return out;
        }
        auto data = parse_event_data(event);
        Value* choices = data ? data->find("choices") : nullptr;
        if (choices == nullptr || !choices->is_array()) return {std::move(event)};
        remember_identity(*data);
        for (Value& choice : choices->as_array()) restore_choice(choice);
        event.data = json::serialize(*data);
        return {std::move(event)};
    }

    std::vector<SseEvent> finish() override {
        std::vector<SseEvent> out;
        for (auto& [index, tail] : restorers_.finish_all()) {
            Value choice = json::object(json::member("index", Value::Number{index}),
                                        json::member("delta", json::object(json::member("content", std::move(tail)))),
                                        json::member("finish_reason", nullptr));
            Value chunk = identity_;
            chunk.set("object", "chat.completion.chunk");
            chunk.set("choices", json::array(std::move(choice)));
            out.push_back({{}, json::serialize(chunk), {}});
        }
        return out;
    }

private:
    void remember_identity(const Value& data) {
        for (const char* key : {"id", "created", "model"}) {
            if (const Value* value = data.find(key)) identity_.set(key, *value);
        }
    }

    void restore_choice(Value& choice) {
        const std::string index = index_of(choice);
        Value* delta = choice.find("delta");
        Value* content = delta != nullptr ? delta->find("content") : nullptr;
        transform_string(content, [&](std::string_view t) { return restorers_.at(index).push(t); });

        const Value* finish_reason = choice.find("finish_reason");
        if (finish_reason == nullptr || finish_reason->is_null()) return;
        std::string tail = restorers_.finish(index);
        if (tail.empty()) return;
        if (content != nullptr && content->is_string()) {
            content->as_string() += tail;
        } else if (delta != nullptr && delta->is_object()) {
            delta->set("content", std::move(tail));
        } else {
            choice.set("delta", json::object(json::member("content", std::move(tail))));
        }
    }

    Restorers restorers_;
    Value identity_ = Value::Object{};
};

class OpenAiDialect final : public ApiDialect {
public:
    std::string_view name() const noexcept override { return "openai"; }

    void anonymize_request(Value& body, const TextTransform& anonymize) const override {
        if (Value* messages = body.find("messages"); messages != nullptr && messages->is_array()) {
            for (Value& message : messages->as_array()) transform_openai_content(message.find("content"), anonymize);
        }
    }

    void restore_response(Value& body, const TextTransform& restore) const override {
        if (Value* choices = body.find("choices"); choices != nullptr && choices->is_array()) {
            for (Value& choice : choices->as_array()) {
                if (Value* message = choice.find("message")) transform_string(message->find("content"), restore);
            }
        }
    }

    std::unique_ptr<StreamRestoration> restore_stream(std::shared_ptr<const Vault> vault) const override {
        return std::make_unique<OpenAiStream>(std::move(vault));
    }
};

}  // namespace

const ApiDialect* dialect_for_path(std::string_view path) noexcept {
    static const AnthropicDialect anthropic;
    static const OpenAiDialect openai;
    if (path == "/v1/messages" || path == "/v1/messages/count_tokens") return &anthropic;
    if (path == "/v1/chat/completions") return &openai;
    return nullptr;
}

}  // namespace sentinela::proxy
