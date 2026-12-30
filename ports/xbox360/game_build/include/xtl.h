#pragma once
// Compatibilità minima riservata al primo gruppo di unità; non è un SDK Xbox.
#include <cstdint>
using UINT = std::uint32_t;
// La convenzione x86 non è applicabile a PowerPC.
#define __fastcall
