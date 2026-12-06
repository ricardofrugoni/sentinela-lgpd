#include <optional>
#include <string>
#include <string_view>

#include "testing.hpp"
#include "token_syntax.hpp"

using namespace sentinela;

namespace {

// Devolve "[TIPO_N]" e quantos bytes foram consumidos, ou "" se não reconheceu.
std::string parse(std::string_view text, std::size_t pos = 0) {
    std::size_t consumed = 0;
    const auto token = parse_token_at(text, pos, consumed);
    if (!token) return "";
    return format_token(*token) + " " + std::to_string(consumed);
}

}  // namespace

TEST_CASE(token_syntax_forma_canonica) {
    CHECK_EQ(parse("[CPF_1]"), "[CPF_1] 7");
    CHECK_EQ(parse("[ENDERECO_12]."), "[ENDERECO_12] 13");
    CHECK_EQ(format_token({EntityType::Phone, 3}), "[TELEFONE_3]");
}

TEST_CASE(token_syntax_variacoes_de_llm) {
    CHECK_EQ(parse("[cpf_1]"), "[CPF_1] 7");
    CHECK_EQ(parse("[Nome_1]"), "[NOME_1] 8");
    CHECK_EQ(parse("CPF_1 e"), "[CPF_1] 5");
    CHECK_EQ(parse("[ CPF_1 ]"), "[CPF_1] 9");
    CHECK_EQ(parse("[CPF 1]"), "[CPF_1] 7");
    CHECK_EQ(parse("[CPF-1]"), "[CPF_1] 7");
    CHECK_EQ(parse("CPF-1."), "[CPF_1] 5");
    CHECK_EQ(parse("**[CPF_1]**", 2), "[CPF_1] 7");
    CHECK_EQ(parse("[NOME_1]'s"), "[NOME_1] 8");
}

TEST_CASE(token_syntax_apelidos_de_tipo) {
    CHECK_EQ(parse("PHONE_1"), "[TELEFONE_1] 7");
    CHECK_EQ(parse("[person-2]"), "[NOME_2] 10");
    CHECK_EQ(parse("[E-MAIL_1]"), "[EMAIL_1] 10");
    CHECK_EQ(parse("E-MAIL-1"), "[EMAIL_1] 8");
}

TEST_CASE(token_syntax_exige_palavra_inteira_sem_colchetes) {
    CHECK_EQ(parse("XCPF_12", 1), "");
    CHECK_EQ(parse("XCPF_12"), "");
    CHECK_EQ(parse("CPF_12a"), "");
    CHECK_EQ(parse("CPF_1_2"), "");
    CHECK_EQ(parse("_CPF_1", 1), "");
    CHECK_EQ(parse("éCPF_1", 2), "");
}

TEST_CASE(token_syntax_espaco_so_entre_colchetes) {
    CHECK_EQ(parse("Nome 1"), "");
    CHECK_EQ(parse("[Nome 1]"), "[NOME_1] 8");
}

TEST_CASE(token_syntax_rejeita_formas_invalidas) {
    CHECK_EQ(parse(""), "");
    CHECK_EQ(parse("[CPF_1"), "");
    CHECK_EQ(parse("[CPF_]"), "");
    CHECK_EQ(parse("[CPF1]"), "");
    CHECK_EQ(parse("[FOO_1]"), "");
    CHECK_EQ(parse("[CPF__1]"), "");
    CHECK_EQ(parse("[TELEFONES_1]"), "");
    CHECK_EQ(parse("[CPF_1234567890]"), "");
    CHECK_EQ(parse("[CPF_123456789]"), "[CPF_123456789] 15");
    std::size_t consumed = 0;
    CHECK(!parse_token_at("CPF_1", 5, consumed));
}
