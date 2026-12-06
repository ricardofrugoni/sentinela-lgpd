#pragma once

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace sentinela {

// Cifra do mapa token -> valor com senha (formato SNTLMAP1: AES-256-GCM, chave derivada por scrypt).
// O Vault continua só com JSON; quem cifra é a camada de arquivo.
class MapCipher {
public:
    virtual ~MapCipher() = default;

    [[nodiscard]] virtual std::string seal(std::string_view plaintext, std::string_view password) const = 0;

    // Lança MapDecryptionError com senha errada ou arquivo adulterado, sem devolver nada parcial.
    [[nodiscard]] virtual std::string open(std::string_view sealed, std::string_view password) const = 0;
};

class MapDecryptionError : public std::runtime_error {
public:
    MapDecryptionError() : std::runtime_error("senha incorreta ou mapa corrompido") {}
};

// Detecta o formato pelo cabeçalho mágico; mapas JSON antigos não o têm.
[[nodiscard]] bool is_sealed_map(std::string_view content) noexcept;

// nullptr quando o build não tem criptografia (SENTINELA_CRYPTO desligado ou OpenSSL ausente).
[[nodiscard]] std::unique_ptr<MapCipher> make_map_cipher();

// Sobrescreve a memória de forma que o compilador não possa eliminar a escrita.
void secure_wipe(std::string& secret) noexcept;

}  // namespace sentinela
