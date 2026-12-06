#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

// Layout do SNTLMAP1. O cabeçalho inteiro (até o nonce) entra como dado autenticado do GCM.
namespace sentinela::crypto {

inline constexpr std::string_view kMapMagic = "SNTLMAP1";
inline constexpr std::uint8_t kMapVersion = 1;
inline constexpr std::uint8_t kKdfScrypt = 1;

inline constexpr std::size_t kKdfParamsSize = 12;  // log2(N), r, p: três uint32 little-endian
inline constexpr std::size_t kSaltSize = 16;
inline constexpr std::size_t kNonceSize = 12;
inline constexpr std::size_t kTagSize = 16;
inline constexpr std::size_t kKeySize = 32;

inline constexpr std::size_t kVersionOffset = kMapMagic.size();
inline constexpr std::size_t kKdfIdOffset = kVersionOffset + 1;
inline constexpr std::size_t kKdfParamsOffset = kKdfIdOffset + 1;
inline constexpr std::size_t kSaltOffset = kKdfParamsOffset + kKdfParamsSize;
inline constexpr std::size_t kNonceOffset = kSaltOffset + kSaltSize;
inline constexpr std::size_t kHeaderSize = kNonceOffset + kNonceSize;

}  // namespace sentinela::crypto
