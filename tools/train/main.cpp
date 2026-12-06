#include <charconv>
#include <chrono>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "sentinela/json.hpp"
#include "sentinela/ner/evaluation.hpp"
#include "sentinela/ner/trainer.hpp"
#include "synthetic_corpus.hpp"

namespace {

using namespace sentinela;

constexpr std::string_view kUsage = R"(sentinela-train: treina o modelo de nomes e endereços com um corpus sintético

Uso:
  sentinela-train --out MODELO [--train N] [--test N] [--epochs N] [--hash-bits N] [--dropout PCT] [--seed N]
                  [--first-names ARQ]
  sentinela-train --export-test ARQ.jsonl [--test N] [--seed N]

--export-test grava, sem treinar, o conjunto de avaliação do benchmark: frases do teste com todos os tipos
anotados (inclusive os estruturados) e identificadores inválidos que não devem ser marcados. Uma linha por frase:
{"text": ..., "entities": [{"type": ..., "begin": ..., "end": ...}]}, com offsets em bytes.

--first-names: léxico de prenomes (um por linha, "#" comenta), embutido no modelo. "" desativa.

Padrões: --train 60000 --test 3000 --epochs 6 --hash-bits 18 --dropout 50 --seed 42
         --first-names )" SENTINELA_DATA_DIR R"(/prenomes-ibge.txt
)";

struct Options {
    bool help = false;
    std::string output_path;
    std::string export_path;
    std::string first_names_path = SENTINELA_DATA_DIR "/prenomes-ibge.txt";
    std::size_t train_size = 60000;
    std::size_t test_size = 3000;
    ner::TrainOptions training;
};

template <typename T>
T parse_number(std::string_view text, std::string_view flag) {
    T value{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) {
        throw std::invalid_argument(std::string(flag) + " espera um número inteiro");
    }
    return value;
}

Options parse_options(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (flag == "-h" || flag == "--help") {
            options.help = true;
            return options;
        }
        if (i + 1 >= argc) throw std::invalid_argument(std::string(flag) + " precisa de um valor");
        const std::string_view value = argv[++i];
        if (flag == "--out") {
            options.output_path = value;
        } else if (flag == "--export-test") {
            options.export_path = value;
        } else if (flag == "--first-names") {
            options.first_names_path = value;
        } else if (flag == "--train") {
            options.train_size = parse_number<std::size_t>(value, flag);
        } else if (flag == "--test") {
            options.test_size = parse_number<std::size_t>(value, flag);
        } else if (flag == "--epochs") {
            options.training.epochs = parse_number<std::size_t>(value, flag);
        } else if (flag == "--hash-bits") {
            options.training.hash_bits = parse_number<unsigned>(value, flag);
        } else if (flag == "--dropout") {
            options.training.identity_dropout = parse_number<unsigned>(value, flag) / 100.0;
        } else if (flag == "--seed") {
            options.training.seed = parse_number<std::uint64_t>(value, flag);
        } else {
            throw std::invalid_argument("opção desconhecida: " + std::string(flag));
        }
    }
    if (options.output_path.empty() == options.export_path.empty()) {
        throw std::invalid_argument("informe --out ou --export-test");
    }
    return options;
}

std::vector<std::string> read_lexicon(const std::string& path) {
    std::vector<std::string> words;
    if (path.empty()) return words;
    std::ifstream in(path);
    if (!in) throw std::runtime_error("não foi possível abrir o léxico " + path);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty() && line.front() != '#') words.push_back(line);
    }
    return words;
}

void print_scores(std::string_view name, const ner::Scores& scores) {
    std::printf("  %-9s precisão %.3f   revocação %.3f   F1 %.3f   (%zu acertos, %zu falsos positivos, %zu perdidos)\n",
                std::string(name).c_str(), scores.precision(), scores.recall(), scores.f1(), scores.true_positives,
                scores.false_positives, scores.false_negatives);
}

double seconds_since(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

void export_benchmark_set(const Options& options) {
    std::ofstream out(options.export_path, std::ios::binary);
    if (!out) throw std::runtime_error("não foi possível gravar " + options.export_path);
    for (const auto& example : training::generate_benchmark_corpus(options.test_size, options.training.seed + 1)) {
        out << "{\"text\": \"" << json::escape(example.text) << "\", \"entities\": [";
        std::string_view separator;
        for (const Match& entity : example.entities) {
            out << separator << "{\"type\": \"" << to_string(entity.type) << "\", \"begin\": " << entity.begin
                << ", \"end\": " << entity.end << '}';
            separator = ", ";
        }
        out << "]}\n";
    }
    if (!out.flush()) throw std::runtime_error("falha ao gravar " + options.export_path);
    std::printf("Conjunto de avaliação (%zu frases) salvo em %s\n", options.test_size, options.export_path.c_str());
}

void train_and_evaluate(const Options& options) {
    const auto train_set = training::generate_corpus(training::Split::Train, options.train_size, options.training.seed);
    const auto test_set = training::generate_corpus(training::Split::Test, options.test_size, options.training.seed + 1);

    ner::TrainOptions training = options.training;
    training.first_names = read_lexicon(options.first_names_path);

    const auto start = std::chrono::steady_clock::now();
    ner::Model model = ner::train(train_set, training);
    std::printf("Treino: %zu frases, %zu épocas, %.1f s\n", train_set.size(), options.training.epochs,
                seconds_since(start));

    const ner::Evaluation full_precision = ner::evaluate(model, test_set);
    model.quantize();
    const ner::Evaluation evaluation = ner::evaluate(model, test_set);
    std::printf("Teste (%zu frases; nomes, ruas e frases ausentes do treino), modelo int8:\n", test_set.size());
    print_scores("NOME", evaluation.person);
    print_scores("ENDERECO", evaluation.address);
    std::printf("  Em float32, antes da quantização: F1 NOME %.3f, ENDERECO %.3f\n", full_precision.person.f1(),
                full_precision.address.f1());

    const auto invented = training::generate_corpus(training::Split::TestInventedNames, options.test_size,
                                                    options.training.seed + 2);
    const ner::Evaluation unseen = ner::evaluate(model, invented);
    std::printf("Teste com nomes e ruas inventados por sílabas, fora do léxico (otimista: o treino usa o mesmo gerador):\n");
    print_scores("NOME*", unseen.person);
    print_scores("ENDERECO*", unseen.address);

    model.save(options.output_path);
    std::printf("Modelo salvo em %s (%.1f MB de pesos)\n", options.output_path.c_str(),
                static_cast<double>(model.weight_bytes()) / 1e6);
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const Options options = parse_options(argc, argv);
        if (options.help) {
            std::cout << kUsage;
        } else if (!options.export_path.empty()) {
            export_benchmark_set(options);
        } else {
            train_and_evaluate(options);
        }
        return 0;
    } catch (const std::invalid_argument& e) {
        std::cerr << "erro: " << e.what() << "\n\n" << kUsage;
    } catch (const std::exception& e) {
        std::cerr << "erro: " << e.what() << '\n';
    }
    return 2;
}
