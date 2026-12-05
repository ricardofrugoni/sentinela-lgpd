#include <charconv>
#include <chrono>
#include <cstdio>
#include <exception>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "sentinela/ner/evaluation.hpp"
#include "sentinela/ner/trainer.hpp"
#include "synthetic_corpus.hpp"

namespace {

using namespace sentinela;

constexpr std::string_view kUsage = R"(sentinela-train: treina o modelo de nomes e endereços com um corpus sintético

Uso:
  sentinela-train --out MODELO [--train N] [--test N] [--epochs N] [--hash-bits N] [--dropout PCT] [--seed N]

Padrões: --train 60000 --test 3000 --epochs 6 --hash-bits 18 --dropout 50 --seed 42
)";

struct Options {
    std::string output_path;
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
        if (i + 1 >= argc) throw std::invalid_argument(std::string(flag) + " precisa de um valor");
        const std::string_view value = argv[++i];
        if (flag == "--out") {
            options.output_path = value;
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
    if (options.output_path.empty()) throw std::invalid_argument("informe --out");
    return options;
}

void print_scores(std::string_view name, const ner::Scores& scores) {
    std::printf("  %-9s precisão %.3f   revocação %.3f   F1 %.3f   (%zu acertos, %zu falsos positivos, %zu perdidos)\n",
                std::string(name).c_str(), scores.precision(), scores.recall(), scores.f1(), scores.true_positives,
                scores.false_positives, scores.false_negatives);
}

double seconds_since(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const Options options = parse_options(argc, argv);
        const auto train_set = training::generate_corpus(training::Split::Train, options.train_size, options.training.seed);
        const auto test_set = training::generate_corpus(training::Split::Test, options.test_size, options.training.seed + 1);

        const auto start = std::chrono::steady_clock::now();
        const ner::Model model = ner::train(train_set, options.training);
        std::printf("Treino: %zu frases, %zu épocas, %.1f s\n", train_set.size(), options.training.epochs,
                    seconds_since(start));

        const ner::Evaluation evaluation = ner::evaluate(model, test_set);
        std::printf("Teste (%zu frases; nomes, ruas e frases ausentes do treino):\n", test_set.size());
        print_scores("NOME", evaluation.person);
        print_scores("ENDERECO", evaluation.address);

        model.save(options.output_path);
        std::printf("Modelo salvo em %s\n", options.output_path.c_str());
        return 0;
    } catch (const std::invalid_argument& e) {
        std::cerr << "erro: " << e.what() << "\n\n" << kUsage;
    } catch (const std::exception& e) {
        std::cerr << "erro: " << e.what() << '\n';
    }
    return 2;
}
