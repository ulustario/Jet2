#pragma once
#include "xtl_abi.hpp"
// I tipi D3D8/Xbox originali sono già descritti da Jet2. Riutilizziamo soltanto
// le dichiarazioni esistenti, senza importare host/D3D8 o altre implementazioni.
#include "jet2_legacy/xtl_d3d8.h"
#include "jet2_legacy/xtl_dsound.h"
static_assert(sizeof(D3DVECTOR) == 12 && sizeof(DWORD) == 4, "ABI scalare originale");
static_assert(sizeof(D3DRECT) == 16 && sizeof(D3DMATRIX) == 64, "ABI strutture D3D");
