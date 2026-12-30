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
#define __fastcall
#define __cdecl
#define __stdcall
#define __ptr32
using DWORD=uint32_t;
using WORD=uint16_t;
using HRESULT=int32_t;
using INT_PTR=intptr_t;
struct D3DVECTOR { float x,y,z; };
