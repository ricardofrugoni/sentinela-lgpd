#pragma once

#include <iosfwd>
#include <memory>
#include <optional>
#include <string>

#include "password.hpp"
#include "sentinela/map_cipher.hpp"
#include "sentinela/vault.hpp"

namespace sentinela::cli {

// Mapa em disco: JSON em texto claro (formato antigo) ou SNTLMAP1 cifrado, detectado pelo cabeçalho.
// Cifra sempre que houver senha; um mapa lido cifrado continua cifrado ao ser regravado.
class MapStore {
public:
    MapStore(std::optional<std::string> password_file, std::ostream& err);

    // Sem arquivo, devolve um mapa vazio (primeiro turno de uma conversa).
    [[nodiscard]] Vault load_or_empty(const std::string& path);
    [[nodiscard]] Vault load(const std::string& path);
    void save(const std::string& path, const Vault& vault);

    void encrypt_in_place(const std::string& path);
    void decrypt_in_place(const std::string& path);

private:
    [[nodiscard]] const MapCipher& cipher() const;
    [[nodiscard]] const Password& password_for_reading();
    [[nodiscard]] const Password& password_for_new_encryption();
    [[nodiscard]] std::string decode(const std::string& path, const std::string& content);

    std::ostream& err_;
    std::unique_ptr<MapCipher> cipher_;
    std::optional<Password> password_;
};

}  // namespace sentinela::cli
