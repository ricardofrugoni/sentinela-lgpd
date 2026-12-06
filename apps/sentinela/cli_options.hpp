#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "sentinela/scanner.hpp"

namespace sentinela::cli {

enum class Command { Help, Version, Scan, Redact, Restore, MapEncrypt, MapDecrypt };
enum class RedactMode { Tag, Mask, Remove };

struct CliOptions {
    Command command = Command::Help;
    std::optional<std::string> input_path;
    ScanOptions scan;
    RedactMode mode = RedactMode::Tag;
    std::optional<std::string> map_path;
    std::optional<std::string> password_file;
    std::optional<std::string> model_path;
    bool json = false;
    bool check = false;
    bool strict = false;
};

class UsageError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] CliOptions parse_cli(int argc, char** argv);
[[nodiscard]] std::string_view usage() noexcept;

}  // namespace sentinela::cli
