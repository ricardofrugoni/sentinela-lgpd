#include "sentinela/masking.hpp"
#include "testing.hpp"

using namespace sentinela;

TEST_CASE(mascara_por_tipo) {
    CHECK_EQ(mask(EntityType::Cpf, "529.982.247-25"), "***.982.247-**");
    CHECK_EQ(mask(EntityType::Cpf, "52998224725"), "***982247**");
    CHECK_EQ(mask(EntityType::Email, "joao@ex.com"), "j***@ex.com");
    CHECK_EQ(mask(EntityType::Phone, "(21) 96808-8030"), "(**) *****-8030");
    CHECK_EQ(mask(EntityType::CreditCard, "4111 1111 1111 1111"), "**** **** **** 1111");
    CHECK_EQ(mask(EntityType::Cep, "20040-002"), "20***-***");
    CHECK_EQ(mask(EntityType::Plate, "BRA2E19"), "*******");
    CHECK_EQ(mask(EntityType::Cnpj, "11.222.333/0001-81"), "**.***.***/****-**");
}
