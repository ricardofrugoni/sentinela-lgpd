#pragma once

#include <string>
#include <string_view>

#include "sentinela/types.hpp"

namespace sentinela {

// Mascaramento irreversível que preserva o formato: "529.982.247-25" -> "***.982.247-**".
[[nodiscard]] std::string mask(EntityType type, std::string_view original);

}  // namespace sentinela
