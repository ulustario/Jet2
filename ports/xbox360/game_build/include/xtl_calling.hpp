#pragma once
// Il GCC PPC utilizza la convenzione di chiamata nativa unica.
#define __fastcall
#define __stdcall
#define __forceinline inline __attribute__((always_inline))
#define __cdecl
#define WINAPI
#define CALLBACK
#define APIENTRY
// Attributi di dichiarazione compatibili, non alterare in silenzio gli altri.
#define __declspec(x) JET2_CORE_DECLSPEC_##x
#define JET2_CORE_DECLSPEC_align(n) __attribute__((aligned(n)))
#define JET2_CORE_DECLSPEC_novtable
#define JET2_CORE_DECLSPEC_selectany __attribute__((weak))

// I nomi del motore non hanno la semantica della libc (es. rint ritorna int).
// Includere prima math.h, altrimenti le macro cambierebbero le dichiarazioni libc.
#ifdef __cplusplus
#include <math.h>
#define fmin game_fmin
#define fmax game_fmax
#define rint game_rint
#endif

// PPC32 nativo: il qualificatore MSVC di puntatore a 32 bit non altera l\u0027ABI.
#define __ptr32

#define __int64 long long
