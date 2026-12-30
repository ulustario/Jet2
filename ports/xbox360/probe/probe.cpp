// Prova indipendente dal gioco: compila codice C++ con il target della Xbox 360.
#include <cstdint>
#include "xsdk/log.h"
static_assert(sizeof(void*) == 4, "Il target deve usare puntatori a 32 bit");
static_assert(__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__, "Il target deve essere big endian");
constexpr std::uint32_t read_le32(const std::uint8_t* p) {
    return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) |
        (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24);
}
int main() {
    // I dati della Xbox originale possono contenere valori little endian.
    constexpr std::uint8_t example[] = {0x78, 0x56, 0x34, 0x12};
    static_assert(read_le32(example) == 0x12345678, "Decodifica little endian errata");
    xsdk_log_write("Jet2 probe: puntatori 32 bit, PowerPC big endian; decodifica LE32 OK");
    return 0;
}
