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
