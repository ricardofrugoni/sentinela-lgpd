#include "map_store.hpp"

#include <filesystem>
#include <ostream>
#include <stdexcept>
#include <utility>

#include "file_io.hpp"

namespace sentinela::cli {

MapStore::MapStore(std::optional<std::string> password_file, std::ostream& err)
    : err_(err), cipher_(make_map_cipher()), password_(configured_password(password_file)) {
    if (password_ && !cipher_) {
        throw std::runtime_error("este build não tem criptografia do mapa (compile com OpenSSL 3 e SENTINELA_CRYPTO)");
    }
}

const MapCipher& MapStore::cipher() const {
    if (!cipher_) throw std::runtime_error("o mapa está cifrado, mas este build não tem suporte a criptografia");
    return *cipher_;
}

const Password& MapStore::password_for_reading() {
    if (!password_) password_ = prompt_password("Senha do mapa: ");
    return *password_;
}

const Password& MapStore::password_for_new_encryption() {
    if (password_) return *password_;
    Password first = prompt_password("Nova senha do mapa: ");
    const Password confirmation = prompt_password("Confirme a senha: ");
    if (first.view() != confirmation.view()) throw std::runtime_error("as senhas não conferem");
    password_ = std::move(first);
    return *password_;
}

std::string MapStore::decode(const std::string& path, const std::string& content) {
    if (sentinela::is_sealed_map(content)) return cipher().open(content, password_for_reading().view());
    if (cipher_) {
        err_ << "aviso: o mapa " << path << " está em texto claro; para cifrá-lo: sentinela map encrypt " << path
             << '\n';
    }
    return content;
}

Vault MapStore::load_or_empty(const std::string& path) {
    if (!std::filesystem::exists(path)) return {};
    return load(path);
}

Vault MapStore::load(const std::string& path) {
    std::string json = decode(path, read_file(path));
    Vault vault = Vault::from_json(json);
    secure_wipe(json);
    return vault;
}

void MapStore::save(const std::string& path, const Vault& vault) {
    std::string json = vault.to_json();
    if (password_) {
        write_private_file(path, cipher().seal(json, password_->view()));
    } else {
        write_private_file(path, json);
        if (cipher_) {
            err_ << "aviso: mapa gravado em texto claro; defina " << kPasswordVariable
                 << " ou use --password-file para cifrá-lo\n";
        }
    }
    secure_wipe(json);
}

void MapStore::encrypt_in_place(const std::string& path) {
    std::string json = read_file(path);
    if (sentinela::is_sealed_map(json)) throw std::runtime_error("o mapa " + path + " já está cifrado");
    (void)Vault::from_json(json);  // não cifra um arquivo que não é um mapa
    write_private_file(path, cipher().seal(json, password_for_new_encryption().view()));
    secure_wipe(json);
}

void MapStore::decrypt_in_place(const std::string& path) {
    const std::string content = read_file(path);
    if (!sentinela::is_sealed_map(content)) throw std::runtime_error("o mapa " + path + " não está cifrado");
    std::string json = cipher().open(content, password_for_reading().view());
    write_private_file(path, json);
    secure_wipe(json);
}

}  // namespace sentinela::cli
