#include <memory>
#include <string>

#include "sentinela/scanner.hpp"
#include "testing.hpp"

using namespace sentinela;

namespace {

std::string found(std::string_view text, ScanOptions options = {}) {
    std::string out;
    for (const Match& m : Scanner(std::move(options)).scan(text)) {
        if (!out.empty()) out += '|';
        out += to_string(m.type);
        out += ':';
        out += text.substr(m.begin, m.length());
    }
    return out;
}

float confidence_of(std::string_view text) {
    const auto matches = Scanner().scan(text);
    return matches.size() == 1 ? matches.front().confidence : -1.0f;
}

}  // namespace

TEST_CASE(cpf_formatado_e_sem_formatacao) {
    CHECK_EQ(found("CPF: 529.982.247-25."), "CPF:529.982.247-25");
    CHECK_EQ(found("cpf 52998224725 ok"), "CPF:52998224725");
}

TEST_CASE(cpf_com_digito_errado) {
    // Formatado com erro de digitação ainda é dado pessoal; sequência de dígitos solta não.
    CHECK_EQ(found("CPF 529.982.247-24"), "CPF:529.982.247-24");
    CHECK(confidence_of("CPF 529.982.247-24") < 0.9f);
    CHECK_EQ(found("pedido 52998224724"), "");
}

TEST_CASE(cpf_dentro_de_numero_maior) {
    CHECK_EQ(found("123.529.982.247-25"), "");
    CHECK_EQ(found("x52998224725"), "");
    CHECK_EQ(found("529982247251"), "");
}

TEST_CASE(cnpj_numerico_e_alfanumerico) {
    CHECK_EQ(found("Empresa 11.222.333/0001-81 ativa"), "CNPJ:11.222.333/0001-81");
    CHECK_EQ(found("cnpj=11222333000181"), "CNPJ:11222333000181");
    CHECK_EQ(found("Novo CNPJ 12.ABC.345/01DE-35"), "CNPJ:12.ABC.345/01DE-35");
    CHECK_EQ(found("NOVO 12ABC34501DE35"), "CNPJ:12ABC34501DE35");
}

TEST_CASE(cnpj_alfanumerico_em_minusculas_so_formatado) {
    CHECK_EQ(found("cnpj 12.abc.345/01de-35"), "CNPJ:12.abc.345/01de-35");
    CHECK_EQ(found("cnpj 12.Abc.345/01dE-35"), "CNPJ:12.Abc.345/01dE-35");
    CHECK_EQ(found("cnpj 12.abc.345/01de-36"), "");
    CHECK_EQ(found("login 12abc34501de35"), "");
}

TEST_CASE(email) {
    CHECK_EQ(found("Fale com Joao.Silva+crm@empresa.com.br."), "EMAIL:Joao.Silva+crm@empresa.com.br");
    CHECK_EQ(found("<ana@x.io>"), "EMAIL:ana@x.io");
    CHECK_EQ(found("usuario@localhost e @mencao"), "");
}

TEST_CASE(telefones) {
    CHECK_EQ(found("+55 21 96808-8030"), "TELEFONE:+55 21 96808-8030");
    CHECK_EQ(found("+5521968088030"), "TELEFONE:+5521968088030");
    CHECK_EQ(found("ligue (21) 3333-4444"), "TELEFONE:(21) 3333-4444");
    CHECK_EQ(found("(11)98765-4321"), "TELEFONE:(11)98765-4321");
    CHECK_EQ(found("zap 21 98765-4321"), "TELEFONE:21 98765-4321");
    CHECK_EQ(found("zap 98765-4321"), "TELEFONE:98765-4321");
    CHECK_EQ(found("zap 21987654321"), "TELEFONE:21987654321");
}

TEST_CASE(telefones_rejeitados) {
    // O DDD 20 não existe, mas o celular continua sendo dado pessoal.
    CHECK_EQ(found("(20) 98765-4321"), "TELEFONE:98765-4321");
    CHECK_EQ(found("(20) 3333-4444"), "");
    CHECK_EQ(found("ramal 1234-5678"), "");
    CHECK_EQ(found("2133334444"), "");
}

TEST_CASE(cep) {
    CHECK_EQ(found("CEP 20040-002, Centro"), "CEP:20040-002");
    CHECK_EQ(found("CEP 20.040-002"), "CEP:20.040-002");
}

TEST_CASE(cartao) {
    CHECK_EQ(found("cartão 4111 1111 1111 1111 val 12/30"), "CARTAO:4111 1111 1111 1111");
    CHECK_EQ(found("5555-5555-5555-4444"), "CARTAO:5555-5555-5555-4444");
    CHECK_EQ(found("amex 3782 822463 10005"), "CARTAO:3782 822463 10005");
    CHECK_EQ(found("4111 1111 1111 1112"), "");
    CHECK_EQ(found("4111 1111-1111 1111"), "");
    CHECK_EQ(found("1111 1111 1111 1117"), "");
}

TEST_CASE(placa) {
    CHECK_EQ(found("placa BRA2E19"), "PLACA:BRA2E19");
    CHECK_EQ(found("placa ABC-1234"), "PLACA:ABC-1234");
    CHECK_EQ(found("modelo XABC1234"), "");
}

TEST_CASE(sobreposicao_prefere_o_mais_longo) {
    CHECK_EQ(found("52998224725@gmail.com"), "EMAIL:52998224725@gmail.com");
    CHECK_EQ(found("+55 21 96808-8030"), "TELEFONE:+55 21 96808-8030");
}

TEST_CASE(texto_sem_dados_pessoais) {
    CHECK_EQ(found("Pedido de 2024-11-05, total R$ 1.234,56, protocolo 12345, ISO 42001."), "");
    CHECK_EQ(found(""), "");
}

TEST_CASE(texto_utf8) {
    CHECK_EQ(found("João, CPF nº 529.982.247-25, mora em São Paulo."), "CPF:529.982.247-25");
}

TEST_CASE(filtro_de_tipos_e_confianca) {
    ScanOptions only_email;
    only_email.types = {EntityType::Email};
    CHECK_EQ(found("529.982.247-25 a@b.com", only_email), "EMAIL:a@b.com");

    ScanOptions strict;
    strict.min_confidence = 0.9f;
    CHECK_EQ(found("CPF 529.982.247-24 e 529.982.247-25", strict), "CPF:529.982.247-25");
}

TEST_CASE(varios_no_mesmo_texto) {
    CHECK_EQ(found("Maria (CPF 111.444.777-35), maria@ex.com.br, (21) 99876-5432, CEP 22041-001."),
             "CPF:111.444.777-35|EMAIL:maria@ex.com.br|TELEFONE:(21) 99876-5432|CEP:22041-001");
}

namespace {

class FixedDetector final : public Detector {
public:
    explicit FixedDetector(Match match) : match_(match) {}
    void scan(std::string_view, std::vector<Match>& out) const override { out.push_back(match_); }

private:
    Match match_;
};

}  // namespace

TEST_CASE(scanner_aceita_detector_injetado) {
    std::vector<std::unique_ptr<Detector>> detectors;
    detectors.push_back(std::make_unique<FixedDetector>(Match{EntityType::Plate, 0, 3, 0.9f}));
    detectors.push_back(std::make_unique<FixedDetector>(Match{EntityType::Cep, 1, 6, 0.6f}));
    detectors.push_back(std::make_unique<FixedDetector>(Match{EntityType::Cpf, 7, 9, 0.1f}));

    const auto matches = Scanner(std::move(detectors), 0.5f).scan("0123456789");
    CHECK_EQ(matches.size(), 1u);
    CHECK(matches.front().type == EntityType::Cep);
}

TEST_CASE(scanner_prioriza_padrao_sobre_modelo) {
    std::vector<std::unique_ptr<Detector>> detectors;
    detectors.push_back(std::make_unique<FixedDetector>(Match{EntityType::Address, 0, 10, 0.95f}));
    detectors.push_back(std::make_unique<FixedDetector>(Match{EntityType::Cpf, 4, 8, 0.6f}));

    const auto matches = Scanner(std::move(detectors), 0.5f).scan("0123456789");
    CHECK_EQ(matches.size(), 1u);
    CHECK(matches.front().type == EntityType::Cpf);
}
