#include "sentinela/map_cipher.hpp"

namespace sentinela {

// Build sem OpenSSL: o mapa só pode ser gravado em texto claro.
std::unique_ptr<MapCipher> make_map_cipher() { return nullptr; }

}  // namespace sentinela
