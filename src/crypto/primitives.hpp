#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

// Primitivas sobre o OpenSSL 3. Expostas separadamente para os testes com vetores do NIST e da RFC 7914.
namespace sentinela::crypto {

using Bytes = std::vector<unsigned char>;
using ByteView = std::span<const unsigned char>;

struct ScryptParams {
    std::uint32_t log2_n;
    std::uint32_t r;
    std::uint32_t p;
};

// Devolve texto cifrado seguido da tag de 16 bytes.
[[nodiscard]] Bytes aes256_gcm_seal(ByteView key, ByteView nonce, ByteView aad, ByteView plaintext);

// nullopt se a tag não confere (senha errada ou dado adulterado).
[[nodiscard]] std::optional<Bytes> aes256_gcm_open(ByteView key, ByteView nonce, ByteView aad, ByteView sealed);

[[nodiscard]] Bytes scrypt(ByteView password, ByteView salt, ScryptParams params, std::size_t length);

[[nodiscard]] Bytes random_bytes(std::size_t count);

void wipe(Bytes& secret) noexcept;

}  // namespace sentinela::crypto
