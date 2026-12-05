#include "sentinela/validators.hpp"
#include "testing.hpp"

using namespace sentinela;

TEST_CASE(cpf_valido) {
    CHECK(validate::cpf("52998224725"));
    CHECK(validate::cpf("11144477735"));
    CHECK(validate::cpf("12345678909"));
}

TEST_CASE(cpf_invalido) {
    CHECK(!validate::cpf("52998224724"));
    CHECK(!validate::cpf("52998224715"));
    CHECK(!validate::cpf("11111111111"));
    CHECK(!validate::cpf("5299822472"));
    CHECK(!validate::cpf("529.982.247-25"));
    CHECK(!validate::cpf(""));
}

TEST_CASE(cnpj_numerico) {
    CHECK(validate::cnpj("11222333000181"));
    CHECK(validate::cnpj("12345678000195"));
    CHECK(!validate::cnpj("11222333000180"));
    CHECK(!validate::cnpj("00000000000000"));
    CHECK(!validate::cnpj("1122233300018"));
}

TEST_CASE(cnpj_alfanumerico) {
    CHECK(validate::cnpj("12ABC34501DE35"));
    CHECK(!validate::cnpj("12ABC34501DE36"));
    CHECK(!validate::cnpj("12abc34501de35"));
    CHECK(!validate::cnpj("12ABC34501DEA5"));
}

TEST_CASE(luhn) {
    CHECK(validate::luhn("4111111111111111"));
    CHECK(validate::luhn("5555555555554444"));
    CHECK(validate::luhn("378282246310005"));
    CHECK(!validate::luhn("4111111111111112"));
    CHECK(!validate::luhn(""));
    CHECK(!validate::luhn("4111 1111"));
}
