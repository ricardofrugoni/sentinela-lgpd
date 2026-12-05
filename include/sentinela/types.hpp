#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace sentinela {

enum class EntityType : std::uint8_t {
    Cpf,
    Cnpj,
    Email,
    Phone,
    Cep,
    CreditCard,
    Plate,
};

inline constexpr std::array kAllEntityTypes = {
    EntityType::Cpf, EntityType::Cnpj,       EntityType::Email, EntityType::Phone,
    EntityType::Cep, EntityType::CreditCard, EntityType::Plate,
};

inline constexpr std::size_t kEntityTypeCount = kAllEntityTypes.size();

[[nodiscard]] std::string_view to_string(EntityType type) noexcept;
[[nodiscard]] std::optional<EntityType> parse_entity_type(std::string_view name) noexcept;

struct Match {
    EntityType type;
    std::size_t begin;  // offsets em bytes, intervalo [begin, end)
    std::size_t end;
    float confidence;

    [[nodiscard]] std::size_t length() const noexcept { return end - begin; }
};

}  // namespace sentinela
