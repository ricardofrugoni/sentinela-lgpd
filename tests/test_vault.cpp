#include <string>
#include <vector>

#include "sentinela/vault.hpp"
#include "testing.hpp"

using namespace sentinela;

TEST_CASE(vault_restaura_apenas_tokens_conhecidos) {
    Vault vault;
    (void)vault.tokenize(EntityType::Email, "maria@ex.com.br");
    CHECK_EQ(vault.restore("Responder a [EMAIL_1]. [EMAIL_9] e [x] ficam."),
             "Responder a maria@ex.com.br. [EMAIL_9] e [x] ficam.");
}

TEST_CASE(vault_json_ida_e_volta) {
    Vault vault;
    (void)vault.tokenize(EntityType::Cpf, "529.982.247-25");
    (void)vault.tokenize(EntityType::Email, "a\"b@ex.com");
    const std::string json = vault.to_json();

    Vault loaded = Vault::from_json(json);
    CHECK_EQ(loaded.to_json(), json);
    CHECK_EQ(loaded.restore("[CPF_1] [EMAIL_1]"), "529.982.247-25 a\"b@ex.com");
}

TEST_CASE(vault_continua_numeracao) {
    Vault loaded = Vault::from_json(R"({"[CPF_1]": "529.982.247-25"})");
    CHECK_EQ(loaded.tokenize(EntityType::Cpf, "52998224725"), "[CPF_1]");
    CHECK_EQ(loaded.tokenize(EntityType::Cpf, "111.444.777-35"), "[CPF_2]");
}

TEST_CASE(vault_json_invalido) {
    CHECK_THROWS(Vault::from_json(R"({"CPF_1": "x"})"));
    CHECK_THROWS(Vault::from_json(R"({"[FOO_1]": "x"})"));
    CHECK_THROWS(Vault::from_json("[]"));
    CHECK_EQ(Vault::from_json("{}").size(), 0u);
}

namespace {

Vault vault_with_cpf_and_name() {
    Vault vault;
    (void)vault.tokenize(EntityType::Cpf, "529.982.247-25");
    (void)vault.tokenize(EntityType::Person, "Helena Prado");
    return vault;
}

}  // namespace

TEST_CASE(vault_restaura_variacoes_de_llm) {
    const Vault vault = vault_with_cpf_and_name();
    CHECK_EQ(vault.restore("cpf_1 Cpf_1 CPF_1 [ CPF_1 ] [CPF 1] [CPF-1] CPF-1"),
             "529.982.247-25 529.982.247-25 529.982.247-25 529.982.247-25 529.982.247-25 529.982.247-25 "
             "529.982.247-25");
    CHECK_EQ(vault.restore("**[CPF_1]** de [Nome_1]'s, PERSON_1 e [person-1]."),
             "**529.982.247-25** de Helena Prado's, Helena Prado e Helena Prado.");
}

TEST_CASE(vault_nao_altera_quase_tokens) {
    const Vault vault = vault_with_cpf_and_name();
    const std::string text = "XCPF_12, CPF_10, CPF_1x, [CPF_9], Nome 1 e [CPF_1 sem fechar";
    RestoreReport report;
    CHECK_EQ(vault.restore(text, &report), "XCPF_12, CPF_10, CPF_1x, [CPF_9], Nome 1 e [529.982.247-25 sem fechar");
    CHECK_EQ(report.unknown_tokens.size(), 2u);
}

TEST_CASE(vault_relata_tokens_desconhecidos_sem_repeticao) {
    const Vault vault = vault_with_cpf_and_name();
    RestoreReport report;
    CHECK_EQ(vault.restore("[CPF_9] [CPF_1] [CPF_9] nome_4", &report), "[CPF_9] 529.982.247-25 [CPF_9] nome_4");
    CHECK(report.unknown_tokens == (std::vector<std::string>{"[CPF_9]", "nome_4"}));

    RestoreReport clean;
    (void)vault.restore("[CPF_1] sem desconhecidos", &clean);
    CHECK(clean.unknown_tokens.empty());
}

TEST_CASE(vault_json_grava_forma_canonica) {
    const Vault loaded = Vault::from_json(R"({"[ cpf-1 ]": "529.982.247-25"})");
    CHECK_EQ(loaded.to_json(), "{\n  \"[CPF_1]\": \"529.982.247-25\"\n}\n");
    CHECK_THROWS(Vault::from_json(R"({"[CPF_1] ": "x"})"));
}
