#include <cstdio>
#include <filesystem>
#include <string>

#include "sentinela/masking.hpp"
#include "sentinela/ner/evaluation.hpp"
#include "sentinela/ner/ner_detector.hpp"
#include "sentinela/ner/tokenizer.hpp"
#include "sentinela/ner/trainer.hpp"
#include "sentinela/vault.hpp"
#include "testing.hpp"

using namespace sentinela;

namespace {

ner::Example sentence(std::string_view before, EntityType type, std::string_view entity, std::string_view after) {
    ner::Example example;
    example.text = std::string(before) + std::string(entity) + std::string(after);
    example.entities.push_back({type, before.size(), before.size() + entity.size(), 1.0f});
    return example;
}

std::vector<ner::Example> toy_corpus() {
    const std::vector<std::string_view> names = {"Carla Mendes", "Paulo Rocha", "Lívia Torres", "Igor Nunes"};
    const std::vector<std::string_view> streets = {"Rua Bela, 10", "Avenida Central 200", "Travessa Azul, 7"};
    std::vector<ner::Example> corpus;
    for (int round = 0; round < 40; ++round) {
        for (const auto name : names) {
            corpus.push_back(sentence("Meu nome é ", EntityType::Person, name, "."));
            corpus.push_back(sentence("Falei com ", EntityType::Person, name, " ontem."));
        }
        for (const auto street : streets) corpus.push_back(sentence("Moro na ", EntityType::Address, street, "."));
        corpus.push_back({"Bom dia, tudo bem?", {}});
    }
    return corpus;
}

const ner::Model& toy_model() {
    static const ner::Model model = ner::train(toy_corpus(), {.epochs = 4, .hash_bits = 14});
    return model;
}

std::string describe(std::string_view text, const std::vector<Match>& matches) {
    std::string out;
    for (const Match& m : matches) {
        if (!out.empty()) out += '|';
        out += std::string(to_string(m.type)) + ":" + std::string(text.substr(m.begin, m.length()));
    }
    return out;
}

}  // namespace

TEST_CASE(tokenizador_separa_palavras_e_pontuacao) {
    const std::string text = "Olá, João D'Ávila!\nRua X";
    std::string joined;
    for (const auto& token : ner::tokenize(text)) {
        joined += std::string(token.text(text)) + (token.starts_line ? "^" : "") + " ";
    }
    CHECK_EQ(joined, "Olá^ , João D'Ávila ! Rua^ X ");
}

TEST_CASE(modelo_aprende_nomes_e_enderecos) {
    const std::string text = "Falei com Igor Nunes ontem. Moro na Rua Bela, 10.";
    CHECK_EQ(describe(text, toy_model().predict(text)), "NOME:Igor Nunes|ENDERECO:Rua Bela, 10");
}

TEST_CASE(modelo_preserva_offsets_em_varias_linhas) {
    const std::string text = "Bom dia, tudo bem?\nMeu nome é Carla Mendes.";
    CHECK_EQ(describe(text, toy_model().predict(text)), "NOME:Carla Mendes");
}

TEST_CASE(modelo_salvo_e_carregado_prediz_igual) {
    const auto path = std::filesystem::temp_directory_path() / "sentinela_teste_modelo.bin";
    toy_model().save(path.string());
    const ner::Model loaded = ner::Model::load(path.string());
    std::filesystem::remove(path);

    const std::string text = "Meu nome é Lívia Torres.";
    CHECK_EQ(describe(text, loaded.predict(text)), describe(text, toy_model().predict(text)));
}

TEST_CASE(modelo_quantizado_e_menor_e_prediz_igual) {
    ner::Model quantized = ner::train(toy_corpus(), {.epochs = 4, .hash_bits = 14});
    const std::size_t float_bytes = quantized.weight_bytes();
    quantized.quantize();
    CHECK_EQ(quantized.weight_bytes() * 4, float_bytes);

    const auto path = std::filesystem::temp_directory_path() / "sentinela_teste_modelo_int8.bin";
    quantized.save(path.string());
    const ner::Model loaded = ner::Model::load(path.string());
    CHECK_EQ(std::filesystem::file_size(path) < float_bytes / 2, true);
    std::filesystem::remove(path);

    const std::string text = "Falei com Igor Nunes ontem. Moro na Rua Bela, 10.";
    CHECK_EQ(describe(text, loaded.predict(text)), describe(text, toy_model().predict(text)));
}

TEST_CASE(modelo_invalido_e_rejeitado) {
    const auto path = std::filesystem::temp_directory_path() / "sentinela_teste_invalido.bin";
    {
        std::FILE* file = std::fopen(path.string().c_str(), "wb");
        std::fputs("isto não é um modelo", file);
        std::fclose(file);
    }
    CHECK_THROWS(ner::Model::load(path.string()));
    std::filesystem::remove(path);
}

TEST_CASE(avaliacao_conta_acertos_exatos) {
    const auto evaluation = ner::evaluate(toy_model(), {sentence("Falei com ", EntityType::Person, "Paulo Rocha", " ontem.")});
    CHECK_EQ(evaluation.person.true_positives, 1u);
    CHECK_EQ(evaluation.person.f1(), 1.0);
}

TEST_CASE(detector_ner_respeita_tipos_habilitados) {
    const auto model = std::make_shared<const ner::Model>(ner::train(toy_corpus(), {.epochs = 4, .hash_bits = 14}));
    const ner::NerDetector only_addresses(model, {EntityType::Address});
    const std::string text = "Falei com Igor Nunes ontem. Moro na Rua Bela, 10.";
    std::vector<Match> found;
    only_addresses.scan(text, found);
    CHECK_EQ(describe(text, found), "ENDERECO:Rua Bela, 10");
}

TEST_CASE(mascara_de_nome_e_endereco) {
    CHECK_EQ(mask(EntityType::Person, "João da Silva"), "J*** d* S****");
    CHECK_EQ(mask(EntityType::Address, "Rua Real Grandeza, 100"), "Rua **** ********, ***");
}

TEST_CASE(vault_ignora_caixa_e_acentos_maiusculos) {
    Vault vault;
    CHECK_EQ(vault.tokenize(EntityType::Person, "João Silva"), "[NOME_1]");
    CHECK_EQ(vault.tokenize(EntityType::Person, "JOÃO SILVA"), "[NOME_1]");
    CHECK_EQ(vault.tokenize(EntityType::Address, "Rua Bela, 10"), "[ENDERECO_1]");
}
