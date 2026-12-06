#include <string>
#include <vector>

#include "sentinela/json.hpp"
#include "sentinela/stream_restorer.hpp"
#include "testing.hpp"

using namespace sentinela;

namespace {

Vault sample_vault() {
    Vault vault;
    (void)vault.tokenize(EntityType::Cpf, "529.982.247-25");
    (void)vault.tokenize(EntityType::Email, "maria@exemplo.com");
    (void)vault.tokenize(EntityType::Person, "Maria Souza");
    return vault;
}

std::string restore_in_pieces(const Vault& vault, const std::vector<std::string>& pieces) {
    StreamRestorer restorer(vault);
    std::string out;
    for (const auto& piece : pieces) out += restorer.push(piece);
    return out + restorer.finish();
}

// Corta o texto em todas as posições possíveis, em 2 e em 3 pedaços.
void check_every_split(const Vault& vault, const std::string& text) {
    const std::string expected = vault.restore(text);
    for (std::size_t i = 0; i <= text.size(); ++i) {
        CHECK_EQ(restore_in_pieces(vault, {text.substr(0, i), text.substr(i)}), expected);
        for (std::size_t j = i; j <= text.size(); ++j) {
            const auto got = restore_in_pieces(vault, {text.substr(0, i), text.substr(i, j - i), text.substr(j)});
            if (got != expected) {
                CHECK_EQ(got, expected);
                return;
            }
        }
    }
}

}  // namespace

TEST_CASE(stream_restaura_token_quebrado_em_2_e_3_pedacos) {
    const Vault vault = sample_vault();
    CHECK_EQ(restore_in_pieces(vault, {"CPF: [CP", "F_1]."}), "CPF: 529.982.247-25.");
    CHECK_EQ(restore_in_pieces(vault, {"Olá, [NO", "ME", "_1]!"}), "Olá, Maria Souza!");
    CHECK_EQ(restore_in_pieces(vault, {"e-mail: email", "_1"}), "e-mail: maria@exemplo.com");
}

TEST_CASE(stream_equivale_ao_restore_do_texto_inteiro) {
    const Vault vault = sample_vault();
    check_every_split(vault, "Olá [NOME_1], seu CPF é [ cpf 1 ] e o e-mail EMAIL-1.");
    check_every_split(vault, "XCPF_1 CPF_10 CPF_1x [CPF_1]x E-MAIL_1 é-cpf_1 [CPF_9]");
    check_every_split(vault, "ação: NOME_1; código CPF_1\nfim");
}

TEST_CASE(stream_emite_cedo_e_retem_so_a_cauda) {
    const Vault vault = sample_vault();
    StreamRestorer restorer(vault);
    CHECK_EQ(restorer.push("Olá, tudo bem? "), "Olá, tudo bem? ");
    CHECK_EQ(restorer.push("Seu CPF é [CPF"), "Seu CPF é ");
    CHECK_EQ(restorer.pending_size(), std::size_t{4});
    CHECK_EQ(restorer.push("_1] ok"), "529.982.247-25 ");
    CHECK_EQ(restorer.finish(), "ok");
}

TEST_CASE(stream_nao_retem_palavra_gigante) {
    const Vault vault = sample_vault();
    StreamRestorer restorer(vault);
    (void)restorer.push(std::string(10000, 'a'));
    CHECK(restorer.pending_size() <= 4096);
}

TEST_CASE(json_dom_ida_e_volta_preserva_ordem_e_numeros) {
    const std::string text =
        R"({"z":1,"a":[true,false,null,-0.5e+3,"ç\n\"x\""],"m":{"k":"v"},"big":12345678901234567890})";
    const json::Value value = json::parse(text);
    CHECK_EQ(json::serialize(value), text);
    CHECK_EQ(value.find("m")->string_at("k"), "v");
    CHECK(value.find("ausente") == nullptr);
    const json::Value unicode = json::parse(R"(  { "u" : "\u00e7\ud83d\ude00" } )");
    CHECK_EQ(unicode.string_at("u"), "ç😀");
}

TEST_CASE(json_dom_edita_e_rejeita_malformado) {
    json::Value value = json::parse(R"({"a":"x","b":2})");
    value.set("a", "y");
    value.set("c", json::Value::Array{json::Value(true)});
    CHECK_EQ(json::serialize(value), R"({"a":"y","b":2,"c":[true]})");
    for (const char* bad : {"", "{", "[1,]", "01", "1.", "-", "tru", "{\"a\" 1}", "[1] 2", "\"\x01\""}) {
        CHECK_THROWS(json::parse(bad));
    }
    CHECK_THROWS(json::parse(std::string(300, '[') + std::string(300, ']')));
    CHECK_THROWS(value.find("a")->as_array());
}
