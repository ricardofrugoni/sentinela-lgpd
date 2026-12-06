#include <algorithm>
#include <memory>

#include "crypto/map_format.hpp"
#include "crypto/primitives.hpp"
#include "sentinela/map_cipher.hpp"

namespace sentinela {
namespace crypto {
namespace {

// 64 MiB de memória por derivação (128 * 2^16 * 8): caro para força bruta, rápido para uma pessoa.
constexpr ScryptParams kDefaultScrypt{16, 8, 1};

// Limites para não aceitar parâmetros de um arquivo malicioso que esgotariam memória ou CPU.
constexpr std::uint32_t kMinLog2N = 10;
constexpr std::uint32_t kMaxLog2N = 22;
constexpr std::uint32_t kMaxR = 32;
constexpr std::uint32_t kMaxP = 16;

ByteView bytes_of(std::string_view text) {
    return {reinterpret_cast<const unsigned char*>(text.data()), text.size()};
}

void put_u32(Bytes& out, std::size_t offset, std::uint32_t value) {
    for (std::size_t k = 0; k < 4; ++k) out[offset + k] = static_cast<unsigned char>(value >> (8 * k));
}

std::uint32_t get_u32(ByteView in, std::size_t offset) {
    std::uint32_t value = 0;
    for (std::size_t k = 0; k < 4; ++k) value |= static_cast<std::uint32_t>(in[offset + k]) << (8 * k);
    return value;
}

Bytes make_header(ScryptParams params) {
    Bytes header(kHeaderSize);
    std::copy(kMapMagic.begin(), kMapMagic.end(), header.begin());
    header[kVersionOffset] = kMapVersion;
    header[kKdfIdOffset] = kKdfScrypt;
    put_u32(header, kKdfParamsOffset, params.log2_n);
    put_u32(header, kKdfParamsOffset + 4, params.r);
    put_u32(header, kKdfParamsOffset + 8, params.p);
    const Bytes salt = random_bytes(kSaltSize);
    const Bytes nonce = random_bytes(kNonceSize);
    std::copy(salt.begin(), salt.end(), header.begin() + kSaltOffset);
    std::copy(nonce.begin(), nonce.end(), header.begin() + kNonceOffset);
    return header;
}

ScryptParams read_params(ByteView header) {
    const ScryptParams params{get_u32(header, kKdfParamsOffset), get_u32(header, kKdfParamsOffset + 4),
                              get_u32(header, kKdfParamsOffset + 8)};
    const bool sane = params.log2_n >= kMinLog2N && params.log2_n <= kMaxLog2N && params.r >= 1 &&
                      params.r <= kMaxR && params.p >= 1 && params.p <= kMaxP;
    if (!sane) throw MapDecryptionError();
    return params;
}

Bytes derive_key(std::string_view password, ByteView header, ScryptParams params) {
    return scrypt(bytes_of(password), header.subspan(kSaltOffset, kSaltSize), params, kKeySize);
}

class OpenSslMapCipher final : public MapCipher {
public:
    [[nodiscard]] std::string seal(std::string_view plaintext, std::string_view password) const override {
        const Bytes header = make_header(kDefaultScrypt);
        Bytes key = derive_key(password, header, kDefaultScrypt);
        const Bytes sealed = aes256_gcm_seal(key, ByteView(header).subspan(kNonceOffset, kNonceSize), header,
                                             bytes_of(plaintext));
        wipe(key);
        std::string out(header.begin(), header.end());
        out.append(sealed.begin(), sealed.end());
        return out;
    }

    [[nodiscard]] std::string open(std::string_view sealed, std::string_view password) const override {
        const ByteView all = bytes_of(sealed);
        if (all.size() < kHeaderSize + kTagSize || !is_sealed_map(sealed)) throw MapDecryptionError();
        const ByteView header = all.first(kHeaderSize);
        if (header[kVersionOffset] != kMapVersion || header[kKdfIdOffset] != kKdfScrypt) throw MapDecryptionError();

        Bytes key = derive_key(password, header, read_params(header));
        auto plaintext = aes256_gcm_open(key, header.subspan(kNonceOffset, kNonceSize), header,
                                         all.subspan(kHeaderSize));
        wipe(key);
        if (!plaintext) throw MapDecryptionError();
        std::string out(plaintext->begin(), plaintext->end());
        wipe(*plaintext);
        return out;
    }
};

}  // namespace
}  // namespace crypto

std::unique_ptr<MapCipher> make_map_cipher() { return std::make_unique<crypto::OpenSslMapCipher>(); }

}  // namespace sentinela
