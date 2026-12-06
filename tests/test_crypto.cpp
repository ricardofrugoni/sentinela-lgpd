#include <string>
#include <string_view>

#include "crypto/map_format.hpp"
#include "crypto/primitives.hpp"
#include "sentinela/map_cipher.hpp"
#include "testing.hpp"

using namespace sentinela;
using crypto::Bytes;

namespace {

Bytes from_hex(std::string_view hex) {
    Bytes bytes;
    for (std::size_t i = 0; i + 1 < hex.size(); i += 2) {
        bytes.push_back(static_cast<unsigned char>(std::stoi(std::string(hex.substr(i, 2)), nullptr, 16)));
    }
    return bytes;
}

std::string to_hex(const Bytes& bytes) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string hex;
    for (const unsigned char b : bytes) {
        hex.push_back(kDigits[b >> 4]);
        hex.push_back(kDigits[b & 0xF]);
    }
    return hex;
}

// Vetores do NIST/McGrew-Viega para GCM com chave de 256 bits (casos 14 e 16).
constexpr std::string_view kKey = "feffe9928665731c6d6a8f9467308308feffe9928665731c6d6a8f9467308308";
constexpr std::string_view kNonce = "cafebabefacedbaddecaf888";
constexpr std::string_view kAad = "feedfacedeadbeeffeedfacedeadbeefabaddad2";
constexpr std::string_view kPlaintext =
    "d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de6"
    "57ba637b39";
constexpr std::string_view kCiphertext =
    "522dc1f099567d07f47f37a32a84427d643a8cdcbfe5c0c97598a2bd2555d1aa8cb08e48590dbb3da7b08b1056828838c5f61e6393ba7a"
    "0abcc9f662";
constexpr std::string_view kTag = "76fc6ece0f4e1768cddf8853bb2d551b";

const MapCipher& cipher() {
    static const auto instance = make_map_cipher();
    return *instance;
}

}  // namespace

TEST_CASE(aes_gcm_vetor_nist_sem_aad) {
    const Bytes zeros16(16, 0);
    const Bytes key(32, 0);
    const Bytes nonce(12, 0);
    CHECK_EQ(to_hex(crypto::aes256_gcm_seal(key, nonce, {}, zeros16)),
             std::string("cea7403d4d606b6e074ec5d3baf39d18") + "d0d1c8a799996bf0265b98b5d48ab919");
}

TEST_CASE(aes_gcm_vetor_nist_com_aad) {
    const Bytes sealed = crypto::aes256_gcm_seal(from_hex(kKey), from_hex(kNonce), from_hex(kAad), from_hex(kPlaintext));
    CHECK_EQ(to_hex(sealed), std::string(kCiphertext) + std::string(kTag));

    const auto opened = crypto::aes256_gcm_open(from_hex(kKey), from_hex(kNonce), from_hex(kAad), sealed);
    CHECK(opened && to_hex(*opened) == kPlaintext);

    Bytes tampered = sealed;
    tampered[3] ^= 1;
    CHECK(!crypto::aes256_gcm_open(from_hex(kKey), from_hex(kNonce), from_hex(kAad), tampered));
    CHECK(!crypto::aes256_gcm_open(from_hex(kKey), from_hex(kNonce), Bytes{}, sealed));
}

TEST_CASE(scrypt_vetor_rfc_7914) {
    const std::string password = "password";
    const std::string salt = "NaCl";
    const Bytes key = crypto::scrypt(Bytes(password.begin(), password.end()), Bytes(salt.begin(), salt.end()),
                                     {10, 8, 16}, 64);
    CHECK_EQ(to_hex(key),
             "fdbabe1c9d3472007856e7190d01e9fe7c6ad7cbc8237830e77376634b3731622eaf30d92e22a3886ff109279d9830dac727afb9"
             "4a83ee6d8360cbdfa2cc0640");
}

TEST_CASE(mapa_cifrado_ida_e_volta) {
    const std::string json = R"({"[CPF_1]": "529.982.247-25"})";
    const std::string sealed = cipher().seal(json, "senha forte");
    CHECK(is_sealed_map(sealed));
    CHECK(!is_sealed_map(json));
    CHECK_EQ(sealed.find("529.982.247-25"), std::string::npos);
    CHECK_EQ(sealed.size(), crypto::kHeaderSize + json.size() + crypto::kTagSize);
    CHECK_EQ(cipher().open(sealed, "senha forte"), json);
}

TEST_CASE(mapa_cifrado_usa_salt_e_nonce_novos) {
    CHECK(cipher().seal("{}", "s") != cipher().seal("{}", "s"));
}

TEST_CASE(mapa_cifrado_rejeita_senha_errada_e_adulteracao) {
    const std::string sealed = cipher().seal(R"({"[EMAIL_1]": "a@b.com"})", "certa");
    CHECK_THROWS(cipher().open(sealed, "errada"));

    // Um byte alterado em cada região: cabeçalho autenticado, salt, nonce, texto cifrado e tag.
    for (const std::size_t position : {crypto::kVersionOffset, crypto::kKdfParamsOffset, crypto::kSaltOffset,
                                       crypto::kNonceOffset, crypto::kHeaderSize + 2, sealed.size() - 1}) {
        std::string tampered = sealed;
        tampered[position] = static_cast<char>(tampered[position] ^ 0x01);
        CHECK_THROWS(cipher().open(tampered, "certa"));
    }
    CHECK_THROWS(cipher().open(sealed.substr(0, crypto::kHeaderSize + 4), "certa"));
}
