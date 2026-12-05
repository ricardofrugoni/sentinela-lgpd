#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "sentinela/types.hpp"

// Esquema BIO: B inicia uma entidade, I a continua, O fica de fora.
namespace sentinela::ner {

enum class Label : std::uint8_t { Outside, BeginPerson, InsidePerson, BeginAddress, InsideAddress };

inline constexpr std::size_t kLabelCount = 5;

using LabelScores = std::array<float, kLabelCount>;

constexpr std::size_t index_of(Label label) noexcept { return static_cast<std::size_t>(label); }
constexpr Label label_at(std::size_t index) noexcept { return static_cast<Label>(index); }

constexpr bool is_begin(Label label) noexcept {
    return label == Label::BeginPerson || label == Label::BeginAddress;
}

constexpr bool is_inside(Label label) noexcept {
    return label == Label::InsidePerson || label == Label::InsideAddress;
}

constexpr std::optional<EntityType> entity_of(Label label) noexcept {
    switch (label) {
        case Label::BeginPerson:
        case Label::InsidePerson: return EntityType::Person;
        case Label::BeginAddress:
        case Label::InsideAddress: return EntityType::Address;
        case Label::Outside: return std::nullopt;
    }
    return std::nullopt;
}

constexpr Label begin_of(EntityType type) noexcept {
    return type == EntityType::Address ? Label::BeginAddress : Label::BeginPerson;
}

constexpr Label inside_of(EntityType type) noexcept {
    return type == EntityType::Address ? Label::InsideAddress : Label::InsidePerson;
}

// I-X só pode vir depois de B-X ou I-X.
constexpr bool valid_transition(Label from, Label to) noexcept {
    return !is_inside(to) || entity_of(from) == entity_of(to);
}

}  // namespace sentinela::ner
