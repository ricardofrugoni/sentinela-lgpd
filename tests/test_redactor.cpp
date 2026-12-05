#include <string>

#include "sentinela/redactor.hpp"
#include "sentinela/scanner.hpp"
#include "testing.hpp"

using namespace sentinela;

namespace {

std::string redact_with(std::string_view text, Replacement& replacement) {
    return redact(text, Scanner().scan(text), replacement);
}

}  // namespace

TEST_CASE(token_mesmo_valor_mesmo_token) {
    Vault vault;
    TokenReplacement tokens(vault);
    CHECK_EQ(redact_with("CPF 529.982.247-25, de novo 52998224725, outro 111.444.777-35", tokens),
             "CPF [CPF_1], de novo [CPF_1], outro [CPF_2]");
    CHECK_EQ(vault.size(), 2u);
}

TEST_CASE(token_email_ignora_maiusculas) {
    Vault vault;
    TokenReplacement tokens(vault);
    CHECK_EQ(redact_with("Ana@Ex.com e ana@ex.com", tokens), "[EMAIL_1] e [EMAIL_1]");
}

TEST_CASE(restaura_resposta_do_llm) {
    Vault vault;
    TokenReplacement tokens(vault);
    const std::string original = "Cliente maria@ex.com.br, tel (21) 99876-5432, pediu reembolso.";
    const std::string anonymized = redact_with(original, tokens);
    CHECK_EQ(anonymized, "Cliente [EMAIL_1], tel [TELEFONE_1], pediu reembolso.");
    CHECK_EQ(vault.restore(anonymized), original);
}

TEST_CASE(mascara_e_rotulo) {
    MaskReplacement masks;
    LabelReplacement labels;
    CHECK_EQ(redact_with("CPF 529.982.247-25", masks), "CPF ***.982.247-**");
    CHECK_EQ(redact_with("CPF 529.982.247-25 e a@b.com", labels), "CPF [CPF] e [EMAIL]");
}

TEST_CASE(redact_rejeita_matches_sobrepostos) {
    LabelReplacement labels;
    const std::vector<Match> overlapping{{EntityType::Cpf, 0, 5, 1.0f}, {EntityType::Cpf, 3, 8, 1.0f}};
    CHECK_THROWS(redact("0123456789", overlapping, labels));
}
