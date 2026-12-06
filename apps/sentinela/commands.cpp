#include "commands.hpp"

#include <algorithm>
#include <optional>
#include <iterator>
#include <memory>
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "file_io.hpp"
#include "map_store.hpp"
#include "scan_report.hpp"
#include "sentinela/ner/model.hpp"
#include "sentinela/ner/ner_detector.hpp"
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

Scanner make_scanner(const CliOptions& options) {
    std::vector<EntityType> pattern_types;
    std::vector<EntityType> model_types;
    std::partition_copy(options.scan.types.begin(), options.scan.types.end(), std::back_inserter(model_types),
                        std::back_inserter(pattern_types), requires_model);

    auto detectors = make_detectors(pattern_types);
    if (!model_types.empty()) {
        auto model = std::make_shared<const ner::Model>(ner::Model::load(*options.model_path));
        detectors.push_back(std::make_unique<ner::NerDetector>(std::move(model), std::move(model_types)));
    }
    return Scanner(std::move(detectors), options.scan.min_confidence);
}

int run_scan(const CliOptions& options, std::ostream& out) {
    const std::string text = read_input(options.input_path);
    const auto findings = locate(text, make_scanner(options).scan(text));
    make_report(options.json)->write(out, findings);
    return options.check && !findings.empty() ? kExitPersonalDataFound : kExitSuccess;
}

int run_redact(const CliOptions& options, std::ostream& out, std::ostream& err) {
    std::optional<MapStore> store;
    Vault vault;
    if (options.map_path) {
        store.emplace(options.password_file, err);
        vault = store->load_or_empty(*options.map_path);
    }
    const std::string text = read_input(options.input_path);
    const auto replacement = make_replacement(options.mode, vault);
    out << redact(text, make_scanner(options).scan(text), *replacement) << std::flush;
    if (store) store->save(*options.map_path, vault);
    return kExitSuccess;
}

void warn_unrestored(const std::vector<std::string>& tokens, std::ostream& err) {
    const bool single = tokens.size() == 1;
    err << "aviso: " << tokens.size() << (single ? " token não restaurado: " : " tokens não restaurados: ");
    std::string_view separator;
    for (const std::string& token : tokens) {
        err << separator << token;
        separator = ", ";
    }
    err << '\n';
}

int run_restore(const CliOptions& options, std::ostream& out, std::ostream& err) {
    const Vault vault = MapStore(options.password_file, err).load(*options.map_path);
    RestoreReport report;
    out << vault.restore(read_input(options.input_path), &report) << std::flush;
    if (report.unknown_tokens.empty()) return kExitSuccess;
    warn_unrestored(report.unknown_tokens, err);
    return options.strict ? kExitTokensNotRestored : kExitSuccess;
}

int run_map(const CliOptions& options, std::ostream& err) {
    MapStore store(options.password_file, err);
    if (options.command == Command::MapEncrypt) {
        store.encrypt_in_place(*options.map_path);
    } else {
        store.decrypt_in_place(*options.map_path);
    }
    return kExitSuccess;
}

}  // namespace

int run(const CliOptions& options, std::ostream& out, std::ostream& err) {
    switch (options.command) {
        case Command::Help: out << usage(); return kExitSuccess;
        case Command::Version: out << "sentinela " << kVersion << '\n'; return kExitSuccess;
        case Command::Scan: return run_scan(options, out);
        case Command::Redact: return run_redact(options, out, err);
        case Command::Restore: return run_restore(options, out, err);
        case Command::MapEncrypt:
        case Command::MapDecrypt: return run_map(options, err);
    }
    return kExitError;
}

}  // namespace sentinela::cli
