#include "FRNG.hpp"
#include "KeyNames.hpp"
#include "HudLayout.hpp"
#include "CharacterSoundTables.hpp"
int test_graph();
int test_regions();
int test_abi();
#include <cstdio>
#include <cstring>
extern "C" void jet2_core_log(const char*);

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
    if (g_hudDigitGlyphs[9].u1 != 0.625f || g_hudGlyphPositions[eHUDGLYPH_SCORE][0] != 163.0f ||
        g_spriteOrigins[4][3].z != 1300.0f) return 6;
    if (CharacterSoundFile(16) != 0x1c || CharacterSoundFile(24) != 0xb ||
        CharacterNameSoundIndex(23) != 0x18 || CharacterEndNameSoundIndex(24) != 0x19 ||
        FlagsLeftLine(7) != 5 || FlagsLeftLine(8) != 0xb) return 7;
    if (int status = test_graph()) return 20 + status;
    if (int status = test_regions()) return 40 + status;
    if (int status = test_abi()) return 60 + status;
#ifdef JET2_REAL_MATH
    jet2_core_log("JET2_REAL_GAME_MATH PASS: matrix GraphSearch, real IsInVolume");
#endif
#ifdef JET2_CORE_HOST
    std::puts("JET2_XTL_ABI PASS: integers, GUID, COM");
#else
    jet2_core_log("JET2_XTL_ABI PASS: integers, GUID, COM");
#endif
#ifdef JET2_CORE_HOST
    std::puts("JET2_GAME_REGIONS PASS: box, challenge, exit name");
#else
    jet2_core_log("JET2_GAME_REGIONS PASS: box, challenge, exit name");
#endif
#ifdef JET2_CORE_HOST
    std::puts("JET2_GAME_LOGIC PASS: HUD, sound indices, GraphSearch");
#else
    jet2_core_log("JET2_GAME_LOGIC PASS: HUD, sound indices, GraphSearch");
#endif
#ifdef JET2_CORE_HOST
    std::puts("JET2_GAME_CORE PASS: FRNG, KeyNames");
#else
    jet2_core_log("JET2_GAME_CORE PASS: FRNG, KeyNames");
#endif
    return 0;
}
