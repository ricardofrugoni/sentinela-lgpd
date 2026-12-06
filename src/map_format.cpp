#include "sentinela/map_cipher.hpp"

#include "crypto/map_format.hpp"

namespace sentinela {

bool is_sealed_map(std::string_view content) noexcept { return content.starts_with(crypto::kMapMagic); }

void secure_wipe(std::string& secret) noexcept {
    volatile char* bytes = secret.data();
    for (std::size_t i = 0; i < secret.size(); ++i) bytes[i] = 0;
    secret.clear();
}

}  // namespace sentinela
