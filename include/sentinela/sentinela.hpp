#pragma once

#include <string_view>

#include "sentinela/detector.hpp"
#include "sentinela/json.hpp"
#include "sentinela/masking.hpp"
#include "sentinela/redactor.hpp"
#include "sentinela/scanner.hpp"
#include "sentinela/types.hpp"
#include "sentinela/validators.hpp"
#include "sentinela/vault.hpp"

#ifndef SENTINELA_VERSION
#define SENTINELA_VERSION "0.0.0-dev"
#endif

namespace sentinela {
inline constexpr std::string_view kVersion = SENTINELA_VERSION;
}  // namespace sentinela
