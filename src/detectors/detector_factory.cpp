#include <algorithm>
#include <stdexcept>
#include <string>
#include <string_view>

#include "ascii.hpp"
#include "detectors/credit_card_detector.hpp"
#include "detectors/email_detector.hpp"
#include "detectors/phone_detector.hpp"
#include "detectors/shape_detector.hpp"
#include "sentinela/detector.hpp"
#include "sentinela/validators.hpp"

namespace sentinela {
namespace {

using detail::Shape;
using detail::ShapeDetector;

constexpr float kValidChecksum = 0.99f;
constexpr float kFormattedWithInvalidChecksum = 0.6f;
constexpr float kCepConfidence = 0.7f;
constexpr float kMercosulPlate = 0.65f;
constexpr float kFormattedPlate = 0.6f;
constexpr float kBarePlate = 0.55f;
constexpr float kRejected = 0.0f;
constexpr std::size_t kMercosulLetterPosition = 4;

// Número formatado com dígito verificador errado costuma ser erro de digitação em um dado real.
float score_cpf(std::string_view compact, bool formatted) {
    if (validate::cpf(compact)) return kValidChecksum;
    return formatted ? kFormattedWithInvalidChecksum : kRejected;
}

float score_cnpj(std::string_view compact, bool formatted) {
    std::string upper(compact);
    std::transform(upper.begin(), upper.end(), upper.begin(), ascii::to_upper);
    if (validate::cnpj(upper)) return kValidChecksum;
    const bool numeric = std::all_of(compact.begin(), compact.end(), [](char c) { return c >= '0' && c <= '9'; });
    return formatted && numeric ? kFormattedWithInvalidChecksum : kRejected;
}

float score_cep(std::string_view, bool) { return kCepConfidence; }

float score_plate(std::string_view compact, bool formatted) {
    const char c = compact[kMercosulLetterPosition];
    if (c >= 'A' && c <= 'Z') return kMercosulPlate;
    return formatted ? kFormattedPlate : kBarePlate;
}

std::unique_ptr<Detector> shape_detector(EntityType type, std::vector<Shape> shapes, detail::Scorer scorer) {
    return std::make_unique<ShapeDetector>(type, std::move(shapes), scorer);
}

}  // namespace

std::unique_ptr<Detector> make_detector(EntityType type) {
    switch (type) {
        case EntityType::Cpf:
            return shape_detector(type, {{"ddd.ddd.ddd-dd", true}, {"ddddddddddd", false}}, score_cpf);
        case EntityType::Cnpj:
            // Minúsculas só com pontuação: sem ela, um login como "mariasouza1985" passaria 1 vez em 100.
            return shape_detector(type, {{"AA.AAA.AAA/AAAA-dd", true}, {"XXXXXXXXXXXXdd", false}}, score_cnpj);
        case EntityType::Cep:
            return shape_detector(type, {{"ddddd-ddd", true}, {"dd.ddd-ddd", true}}, score_cep);
        case EntityType::Plate:
            return shape_detector(type, {{"LLLdLdd", true}, {"LLL-dddd", true}, {"LLLdddd", false}}, score_plate);
        case EntityType::Email: return std::make_unique<detail::EmailDetector>();
        case EntityType::Phone: return std::make_unique<detail::PhoneDetector>();
        case EntityType::CreditCard: return std::make_unique<detail::CreditCardDetector>();
        case EntityType::Person:
        case EntityType::Address: throw std::invalid_argument("NOME e ENDERECO exigem um modelo treinado");
    }
    throw std::invalid_argument("tipo de entidade desconhecido");
}

std::vector<std::unique_ptr<Detector>> make_detectors(const std::vector<EntityType>& types) {
    std::vector<EntityType> unique_types = types;
    std::sort(unique_types.begin(), unique_types.end());
    unique_types.erase(std::unique(unique_types.begin(), unique_types.end()), unique_types.end());

    std::vector<std::unique_ptr<Detector>> detectors;
    detectors.reserve(unique_types.size());
    for (const EntityType type : unique_types) detectors.push_back(make_detector(type));
    return detectors;
}

}  // namespace sentinela
