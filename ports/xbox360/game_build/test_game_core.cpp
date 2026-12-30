#include "FRNG.hpp"
#include "KeyNames.hpp"
#include <cstdio>
#include <cstring>
#ifndef JET2_CORE_HOST
#include "xsdk/log.h"
#endif

static_assert(sizeof(FRNG) == 4, "Layout originale FRNG");
#ifndef JET2_CORE_HOST
static_assert(sizeof(void*) == 4, "ABI Xbox 360");
static_assert(__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__, "Ordine byte Xbox 360");
#endif

int main() {
    // Verifica direttamente simboli e funzioni delle unità decompilate.
    FRNG rng;
    if (rng.state != 0 || g_fRng.state != 0) return 1;
    rng.seed(0x8000);
    if (rng.state != 0 || StepRng(&rng) != 971) return 2;
    if (rng.get() != (float)((971 * 141 + 971) & 32767) / 32768.0f) return 3;
    rng.seed(0xffffffff);
    if (rng.state != 32767 || StepRng(&rng) != 830) return 4;
    if (std::strcmp(keyStrings[0], "Non") || std::strcmp(keyStrings[25], "Garage")) return 5;
#ifdef JET2_CORE_HOST
    std::puts("JET2_GAME_CORE PASS: FRNG, KeyNames");
#else
    xsdk_log_write("JET2_GAME_CORE PASS: FRNG, KeyNames");
#endif
    return 0;
}
