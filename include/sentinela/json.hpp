#pragma once

#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace sentinela::json {

[[nodiscard]] std::string escape(std::string_view s);

// Objeto plano com valores string: {"chave": "valor", ...}. Lança std::runtime_error se malformado.
[[nodiscard]] std::vector<std::pair<std::string, std::string>> parse_string_object(std::string_view text);

// Documento JSON mínimo. Objetos preservam a ordem das chaves e números guardam o texto original,
// para que um documento lido e regravado mude só o que foi editado.
class Value {
public:
    struct Number {
        std::string text;
        friend bool operator==(const Number&, const Number&) = default;
    };
    using Array = std::vector<Value>;
    using Object = std::vector<std::pair<std::string, Value>>;

    Value() = default;
    Value(std::nullptr_t) {}
    Value(bool value) : data_(value) {}
    Value(Number value) : data_(std::move(value)) {}
    Value(std::string value) : data_(std::move(value)) {}
    Value(const char* value) : data_(std::string(value)) {}
    Value(Array value) : data_(std::move(value)) {}
    Value(Object value) : data_(std::move(value)) {}

    [[nodiscard]] bool is_null() const noexcept { return std::holds_alternative<std::nullptr_t>(data_); }
    [[nodiscard]] bool is_string() const noexcept { return std::holds_alternative<std::string>(data_); }
    [[nodiscard]] bool is_array() const noexcept { return std::holds_alternative<Array>(data_); }
    [[nodiscard]] bool is_object() const noexcept { return std::holds_alternative<Object>(data_); }
    [[nodiscard]] bool is_true() const noexcept;

    // Lançam std::runtime_error se o tipo não confere.
    [[nodiscard]] std::string& as_string();
    [[nodiscard]] const std::string& as_string() const;
    [[nodiscard]] Array& as_array();
    [[nodiscard]] const Array& as_array() const;
    [[nodiscard]] Object& as_object();
    [[nodiscard]] const Object& as_object() const;

    // Membro de um objeto; nullptr se não for objeto ou se a chave não existir.
    // Proibidos em temporários: o resultado apontaria para um documento já destruído.
    [[nodiscard]] Value* find(std::string_view key) & noexcept;
    [[nodiscard]] const Value* find(std::string_view key) const& noexcept;
    const Value* find(std::string_view key) && = delete;
    // String de um membro; vazia se ausente ou de outro tipo.
    [[nodiscard]] std::string_view string_at(std::string_view key) const& noexcept;
    std::string_view string_at(std::string_view key) && = delete;
    // Insere ou substitui um membro, preservando a posição de um membro existente.
    Value& set(std::string_view key, Value value);

    template <typename Visitor>
    decltype(auto) visit(Visitor&& visitor) const {
        return std::visit(std::forward<Visitor>(visitor), data_);
    }

    friend bool operator==(const Value&, const Value&) = default;

private:
    std::variant<std::nullptr_t, bool, Number, std::string, Array, Object> data_;
};

using Member = Value::Object::value_type;

[[nodiscard]] inline Member member(std::string key, Value value) {
    return {std::move(key), std::move(value)};
}

// Montam arrays e objetos movendo cada item. Uma lista entre chaves copiaria os itens, e o GCC 15
// acusa um falso "maybe-uninitialized" na cópia do std::variant interno.
template <typename... Items>
[[nodiscard]] Value array(Items&&... items) {
    Value::Array result;
    result.reserve(sizeof...(Items));
    (result.emplace_back(std::forward<Items>(items)), ...);
    return Value(std::move(result));
}

template <typename... Members>
[[nodiscard]] Value object(Members&&... members) {
    static_assert((std::is_same_v<std::remove_cvref_t<Members>, Member> && ...), "use json::member(chave, valor)");
    Value::Object result;
    result.reserve(sizeof...(Members));
    (result.emplace_back(std::forward<Members>(members)), ...);
    return Value(std::move(result));
}

// Lança std::runtime_error se malformado ou aninhado além de 256 níveis.
[[nodiscard]] Value parse(std::string_view text);
[[nodiscard]] std::string serialize(const Value& value);

}  // namespace sentinela::json
