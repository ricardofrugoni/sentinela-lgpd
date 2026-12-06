#include "cli_options.hpp"

#include <algorithm>
#include <charconv>
#include <vector>

namespace sentinela::cli {
namespace {

constexpr std::string_view kUsage = R"(sentinela: detecta e anonimiza dados pessoais (LGPD) antes de enviar textos a LLMs

Uso:
  sentinela scan    [opções] [ARQUIVO]        lista os dados pessoais encontrados, sem exibi-los
  sentinela redact  [opções] [ARQUIVO]        escreve o texto anonimizado na saída padrão
  sentinela restore --map MAPA [ARQUIVO]      troca os tokens pelos valores originais,
                                              inclusive variações como cpf_1 e [ CPF 1 ]
  sentinela map encrypt|decrypt MAPA          cifra ou decifra um mapa existente

Sem ARQUIVO, ou com "-", lê da entrada padrão.

Opções:
  --types LISTA          tipos a detectar, separados por vírgula
                         (cpf,cnpj,email,telefone,cep,cartao,placa,nome,endereco; padrão: todos)
  --model MODELO         scan/redact: modelo treinado por sentinela-train, que ativa nome e endereco
  --min-confidence N     ignora detecções com confiança abaixo de N (padrão: 0.5)
  --mode MODO            redact: tag (padrão, reversível), mask ou remove
  --map MAPA             redact: cria ou atualiza o mapa token -> valor original
                         restore: mapa a usar
  --password-file ARQ    redact/restore/map: arquivo com a senha do mapa (primeira linha)
  --json                 scan: relatório em JSON
  --check                scan: termina com código 1 se encontrar dados pessoais
  --strict               restore: termina com código 1 se algum token não for restaurado
  -h, --help             mostra esta ajuda
  --version              mostra a versão

Mapa cifrado: com senha disponível (--password-file ou a variável SENTINELA_MAP_PASSWORD), o mapa é
gravado com AES-256-GCM e chave derivada por scrypt. Sem senha configurada, um mapa cifrado pede a senha
no terminal. Mapas JSON antigos continuam sendo lidos.

Códigos de saída: 0 sucesso, 1 dados encontrados (scan --check) ou token não restaurado
(restore --strict), 2 erro.
)";

struct RawArguments {
    std::vector<std::string_view> positional;
    bool mode_given = false;
    bool types_given = false;
};

std::vector<EntityType> parse_types(std::string_view list) {
    std::vector<EntityType> types;
    while (!list.empty()) {
        const std::size_t comma = list.find(',');
        const std::string_view name = list.substr(0, comma);
        if (!name.empty()) {
            const auto type = parse_entity_type(name);
            if (!type) throw UsageError("tipo desconhecido: " + std::string(name));
            types.push_back(*type);
        }
        list.remove_prefix(comma == std::string_view::npos ? list.size() : comma + 1);
    }
    if (types.empty()) throw UsageError("--types precisa de ao menos um tipo");
    return types;
}

float parse_confidence(std::string_view text) {
    float value = 0.0f;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value < 0.0f || value > 1.0f) {
        throw UsageError("--min-confidence deve ser um número entre 0 e 1");
    }
    return value;
}

RedactMode parse_mode(std::string_view name) {
    if (name == "tag") return RedactMode::Tag;
    if (name == "mask") return RedactMode::Mask;
    if (name == "remove") return RedactMode::Remove;
    throw UsageError("modo inválido (use tag, mask ou remove)");
}

Command parse_command(std::string_view name) {
    if (name == "scan") return Command::Scan;
    if (name == "redact") return Command::Redact;
    if (name == "restore") return Command::Restore;
    throw UsageError("comando desconhecido: " + std::string(name));
}

bool is_option(std::string_view arg) noexcept { return arg.size() > 1 && arg.front() == '-'; }

RawArguments parse_flags(int argc, char** argv, CliOptions& options) {
    RawArguments raw;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        const auto value = [&]() -> std::string_view {
            if (i + 1 >= argc) throw UsageError(std::string(arg) + " precisa de um valor");
            return argv[++i];
        };
        if (arg == "--types") {
            options.scan.types = parse_types(value());
            raw.types_given = true;
        } else if (arg == "--min-confidence") {
            options.scan.min_confidence = parse_confidence(value());
        } else if (arg == "--mode") {
            options.mode = parse_mode(value());
            raw.mode_given = true;
        } else if (arg == "--map") {
            options.map_path = std::string(value());
        } else if (arg == "--password-file") {
            options.password_file = std::string(value());
        } else if (arg == "--model") {
            options.model_path = std::string(value());
        } else if (arg == "--json") {
            options.json = true;
        } else if (arg == "--check") {
            options.check = true;
        } else if (arg == "--strict") {
            options.strict = true;
        } else if (is_option(arg)) {
            throw UsageError("opção desconhecida: " + std::string(arg));
        } else {
            raw.positional.push_back(arg);
        }
    }
    return raw;
}

// sentinela map encrypt|decrypt MAPA
void assign_map_command(const RawArguments& raw, CliOptions& options) {
    if (raw.positional.size() != 3) throw UsageError("uso: sentinela map encrypt|decrypt MAPA");
    const std::string_view action = raw.positional[1];
    if (action == "encrypt") {
        options.command = Command::MapEncrypt;
    } else if (action == "decrypt") {
        options.command = Command::MapDecrypt;
    } else {
        throw UsageError("ação de map desconhecida: " + std::string(action) + " (use encrypt ou decrypt)");
    }
    if (options.map_path) throw UsageError("em map, informe o mapa como argumento, sem --map");
    options.map_path = std::string(raw.positional[2]);
}

void assign_positionals(const RawArguments& raw, CliOptions& options) {
    if (raw.positional.empty()) throw UsageError("informe um comando");
    if (raw.positional[0] == "map") return assign_map_command(raw, options);
    if (raw.positional.size() > 2) throw UsageError("apenas um arquivo de entrada por vez");
    options.command = parse_command(raw.positional[0]);
    if (raw.positional.size() == 2 && raw.positional[1] != "-") options.input_path = std::string(raw.positional[1]);
}

void validate_combination(const RawArguments& raw, const CliOptions& o) {
    const bool scan = o.command == Command::Scan;
    const bool redact = o.command == Command::Redact;
    const bool restore = o.command == Command::Restore;
    const bool map = o.command == Command::MapEncrypt || o.command == Command::MapDecrypt;
    if (map && (raw.types_given || raw.mode_given || o.model_path || o.json || o.check || o.strict)) {
        throw UsageError("map aceita só --password-file");
    }
    if (o.password_file && scan) throw UsageError("--password-file não vale para scan");
    if (o.password_file && redact && !o.map_path) throw UsageError("--password-file exige --map");
    if ((o.json || o.check) && !scan) throw UsageError("--json e --check valem só para scan");
    if (o.strict && !restore) throw UsageError("--strict vale só para restore");
    if (raw.mode_given && !redact) throw UsageError("--mode vale só para redact");
    if (scan && o.map_path) throw UsageError("--map não vale para scan");
    if (restore && !o.map_path) throw UsageError("restore precisa de --map");
    if (redact && o.map_path && o.mode != RedactMode::Tag) throw UsageError("--map só faz sentido no modo tag");
    if (restore && o.model_path) throw UsageError("--model não vale para restore");
    const bool needs_model = std::any_of(o.scan.types.begin(), o.scan.types.end(), requires_model);
    if (needs_model && !o.model_path && !map) throw UsageError("nome e endereco exigem --model");
}

void include_model_types(const RawArguments& raw, CliOptions& options) {
    if (!options.model_path || raw.types_given) return;
    options.scan.types.insert(options.scan.types.end(), kModelEntityTypes.begin(), kModelEntityTypes.end());
}

std::optional<Command> informational_command(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "-h" || arg == "--help") return Command::Help;
        if (arg == "--version") return Command::Version;
    }
    return std::nullopt;
}

}  // namespace

CliOptions parse_cli(int argc, char** argv) {
    CliOptions options;
    if (const auto command = informational_command(argc, argv)) {
        options.command = *command;
        return options;
    }
    const RawArguments raw = parse_flags(argc, argv, options);
    assign_positionals(raw, options);
    include_model_types(raw, options);
    validate_combination(raw, options);
    return options;
}

std::string_view usage() noexcept { return kUsage; }

}  // namespace sentinela::cli
