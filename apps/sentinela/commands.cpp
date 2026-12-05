#include "commands.hpp"

#include <filesystem>
#include <memory>
#include <ostream>
#include <stdexcept>

#include "file_io.hpp"
#include "scan_report.hpp"
#include "sentinela/sentinela.hpp"

namespace sentinela::cli {
namespace {

std::unique_ptr<ReportWriter> make_report(bool json) {
    if (json) return std::make_unique<JsonReport>();
    return std::make_unique<TextReport>();
}

std::unique_ptr<Replacement> make_replacement(RedactMode mode, Vault& vault) {
    switch (mode) {
        case RedactMode::Tag: return std::make_unique<TokenReplacement>(vault);
        case RedactMode::Mask: return std::make_unique<MaskReplacement>();
        case RedactMode::Remove: return std::make_unique<LabelReplacement>();
    }
    throw std::logic_error("modo de anonimização desconhecido");
}

Vault load_vault_if_exists(const std::optional<std::string>& path) {
    if (!path || !std::filesystem::exists(*path)) return {};
    return Vault::from_json(read_file(*path));
}

int run_scan(const CliOptions& options, std::ostream& out) {
    const std::string text = read_input(options.input_path);
    const auto findings = locate(text, Scanner(options.scan).scan(text));
    make_report(options.json)->write(out, findings);
    return options.check && !findings.empty() ? kExitPersonalDataFound : kExitSuccess;
}

int run_redact(const CliOptions& options, std::ostream& out) {
    Vault vault = load_vault_if_exists(options.map_path);
    const std::string text = read_input(options.input_path);
    const auto replacement = make_replacement(options.mode, vault);
    out << redact(text, Scanner(options.scan).scan(text), *replacement) << std::flush;
    if (options.map_path) write_private_file(*options.map_path, vault.to_json());
    return kExitSuccess;
}

int run_restore(const CliOptions& options, std::ostream& out) {
    const Vault vault = Vault::from_json(read_file(*options.map_path));
    out << vault.restore(read_input(options.input_path));
    return kExitSuccess;
}

}  // namespace

int run(const CliOptions& options, std::ostream& out) {
    switch (options.command) {
        case Command::Help: out << usage(); return kExitSuccess;
        case Command::Version: out << "sentinela " << kVersion << '\n'; return kExitSuccess;
        case Command::Scan: return run_scan(options, out);
        case Command::Redact: return run_redact(options, out);
        case Command::Restore: return run_restore(options, out);
    }
    return kExitError;
}

}  // namespace sentinela::cli
