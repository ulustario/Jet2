#pragma once
// Compatibilità minima riservata al gruppo di unità con ABI numerica originale.
// Non sostituisce le API grafiche o audio Xbox.
#include <cstdint>
using UINT = std::uint32_t;
using DWORD = std::uint32_t;
using WORD = std::uint16_t;
using BYTE = std::uint8_t;
using BOOL = std::int32_t;
using HRESULT = std::int32_t;
struct D3DVECTOR { float x, y, z; };
#define __fastcall
#define __stdcall
#define __cdecl
// Soltanto align(n) è richiesto dalle intestazioni ammesse; gli altri usi
// devono restare errori, non trasformarsi in un attributo ignorato.
#define __declspec(x) JET2_CORE_DECLSPEC_##x
#define JET2_CORE_DECLSPEC_align(n) __attribute__((aligned(n)))
static_assert(sizeof(D3DVECTOR) == 12 && sizeof(DWORD) == 4, "ABI scalare originale");
