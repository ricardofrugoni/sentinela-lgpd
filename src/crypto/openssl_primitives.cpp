#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <memory>
#include <stdexcept>

#include "crypto/primitives.hpp"

namespace sentinela::crypto {
namespace {

constexpr int kTagSize = 16;
constexpr std::uint64_t kScryptMaxMemory = 512ull * 1024 * 1024;

using CipherContext = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;

CipherContext new_context() {
    CipherContext context(EVP_CIPHER_CTX_new(), &EVP_CIPHER_CTX_free);
    if (!context) throw std::runtime_error("OpenSSL: falha ao criar o contexto de cifra");
    return context;
}

void check(int result, const char* step) {
    if (result != 1) throw std::runtime_error(std::string("OpenSSL: falha em ") + step);
}

int length_of(std::size_t size) {
    if (size > static_cast<std::size_t>(INT32_MAX)) throw std::runtime_error("mapa grande demais para cifrar");
    return static_cast<int>(size);
}

void start(EVP_CIPHER_CTX* context, bool encrypt, ByteView key, ByteView nonce, ByteView aad) {
    check(EVP_CipherInit_ex(context, EVP_aes_256_gcm(), nullptr, nullptr, nullptr, encrypt ? 1 : 0), "init");
    check(EVP_CIPHER_CTX_ctrl(context, EVP_CTRL_GCM_SET_IVLEN, length_of(nonce.size()), nullptr), "iv");
    check(EVP_CipherInit_ex(context, nullptr, nullptr, key.data(), nonce.data(), -1), "chave");
    int ignored = 0;
    if (!aad.empty()) check(EVP_CipherUpdate(context, nullptr, &ignored, aad.data(), length_of(aad.size())), "aad");
}

}  // namespace

Bytes aes256_gcm_seal(ByteView key, ByteView nonce, ByteView aad, ByteView plaintext) {
    const CipherContext context = new_context();
    start(context.get(), true, key, nonce, aad);
    Bytes out(plaintext.size() + kTagSize);
    int written = 0;
    int final_written = 0;
    check(EVP_EncryptUpdate(context.get(), out.data(), &written, plaintext.data(), length_of(plaintext.size())),
          "cifrar");
    check(EVP_EncryptFinal_ex(context.get(), out.data() + written, &final_written), "finalizar");
    check(EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_GET_TAG, kTagSize, out.data() + plaintext.size()), "tag");
    return out;
}

std::optional<Bytes> aes256_gcm_open(ByteView key, ByteView nonce, ByteView aad, ByteView sealed) {
    if (sealed.size() < static_cast<std::size_t>(kTagSize)) return std::nullopt;
    const ByteView ciphertext = sealed.first(sealed.size() - kTagSize);
    Bytes tag(sealed.end() - kTagSize, sealed.end());

    const CipherContext context = new_context();
    start(context.get(), false, key, nonce, aad);
    Bytes out(ciphertext.size());
    int written = 0;
    int final_written = 0;
    check(EVP_DecryptUpdate(context.get(), out.data(), &written, ciphertext.data(), length_of(ciphertext.size())),
          "decifrar");
    check(EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_TAG, kTagSize, tag.data()), "tag");
    if (EVP_DecryptFinal_ex(context.get(), out.data() + written, &final_written) != 1) {
        wipe(out);
        return std::nullopt;
    }
    return out;
}

Bytes scrypt(ByteView password, ByteView salt, ScryptParams params, std::size_t length) {
    Bytes key(length);
    const std::uint64_t n = std::uint64_t{1} << params.log2_n;
    check(EVP_PBE_scrypt(reinterpret_cast<const char*>(password.data()), password.size(), salt.data(), salt.size(), n,
                         params.r, params.p, kScryptMaxMemory, key.data(), key.size()),
          "scrypt");
    return key;
}

Bytes random_bytes(std::size_t count) {
    Bytes bytes(count);
    check(RAND_bytes(bytes.data(), length_of(count)), "gerar bytes aleatórios");
    return bytes;
}

void wipe(Bytes& secret) noexcept {
    OPENSSL_cleanse(secret.data(), secret.size());
    secret.clear();
}

}  // namespace sentinela::crypto
