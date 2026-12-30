#pragma once
// Fixture SOLO per il test d'unità. Le firme e strutture MMatrix/MMath
// vengono invece dagli header originali di Jet2Decomp.
#include <stdint.h>
#include <stddef.h>
#include <math.h>
// Stessi alias di x64/include/posix.h per evitare collisioni con la libc.
#define rint game_rint
#define fmin game_fmin
#define fmax game_fmax
#ifdef __fastcall
#undef __fastcall
#endif
#define __fastcall
#ifdef __cdecl
#undef __cdecl
#endif
#define __cdecl
#ifdef __stdcall
#undef __stdcall
#endif
#define __stdcall
#ifdef __ptr32
#undef __ptr32
#endif
#define __ptr32
using DWORD=uint32_t;
using WORD=uint16_t;
using HRESULT=int32_t;
using INT_PTR=intptr_t;
struct D3DVECTOR { float x,y,z; };
