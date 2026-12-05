#include "sentinela/types.hpp"

#include <algorithm>

#include "ascii.hpp"

namespace sentinela {
namespace {

struct Name {
    EntityType type;
    std::string_view canonical;
    std::string_view alias;
};

constexpr std::array kNames = {
    Name{EntityType::Cpf, "CPF", "CPF"},
    Name{EntityType::Cnpj, "CNPJ", "CNPJ"},
    Name{EntityType::Email, "EMAIL", "E-MAIL"},
    Name{EntityType::Phone, "TELEFONE", "PHONE"},
    Name{EntityType::Cep, "CEP", "ZIP"},
    Name{EntityType::CreditCard, "CARTAO", "CARD"},
    Name{EntityType::Plate, "PLACA", "PLATE"},
    Name{EntityType::Person, "NOME", "PERSON"},
    Name{EntityType::Address, "ENDERECO", "ADDRESS"},
};

bool iequals(std::string_view a, std::string_view b) noexcept {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return ascii::to_upper(x) == ascii::to_upper(y);
           });
}

}  // namespace

std::string_view to_string(EntityType type) noexcept {
    for (const auto& name : kNames) {
        if (name.type == type) return name.canonical;
    }
    return "DESCONHECIDO";
}

std::optional<EntityType> parse_entity_type(std::string_view name) noexcept {
    for (const auto& entry : kNames) {
        if (iequals(name, entry.canonical) || iequals(name, entry.alias)) return entry.type;
    }
    return std::nullopt;
}

}  // namespace sentinela
