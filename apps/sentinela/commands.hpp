#pragma once

#include <iosfwd>

#include "cli_options.hpp"

namespace sentinela::cli {

inline constexpr int kExitSuccess = 0;
inline constexpr int kExitPersonalDataFound = 1;
inline constexpr int kExitTokensNotRestored = 1;
inline constexpr int kExitError = 2;

[[nodiscard]] int run(const CliOptions& options, std::ostream& out, std::ostream& err);

}  // namespace sentinela::cli
