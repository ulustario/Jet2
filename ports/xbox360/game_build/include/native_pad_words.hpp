#pragma once
#include <cstdint>

namespace jet2::xbox360 {
// PadState::buttonsA/B/C espongono quattro byte consecutivi di rgbButtons,
// NON DWORD numerici nativi della CPU. L'Xbox originale li interpretava LE.
// Conservare i byte del tracker e normalizzare solo queste parole in PadHost.
inline std::uint32_t LegacyPadWord(const void* raw) {
    const auto* p=static_cast<const unsigned char*>(raw);
    return std::uint32_t(p[0]) | (std::uint32_t(p[1])<<8) |
           (std::uint32_t(p[2])<<16) | (std::uint32_t(p[3])<<24);
}
}
