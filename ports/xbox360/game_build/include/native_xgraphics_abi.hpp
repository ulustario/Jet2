#pragma once
// ABI XGraphics originale (solo TU s3_intrf), formati da XDK/D3D/pixeljar.hpp.
// Il simbolo pubblico XGCompressRect ha linkage C e parametri DWORD x86/PPC32.
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>
#include "native_texel_le.hpp"
typedef uint32_t DWORD;
typedef uint16_t WORD;
typedef uint8_t BYTE;
typedef int32_t HRESULT;
typedef int BOOL;
typedef float FLOAT;
typedef void* LPVOID;
enum D3DFORMAT : uint32_t {
    D3DFMT_DXT1=0x0C,D3DFMT_DXT2=0x0E,D3DFMT_DXT4=0x0F,
    D3DFMT_LIN_A1R5G5B5=0x10,D3DFMT_LIN_R5G6B5=0x11,D3DFMT_LIN_A8R8G8B8=0x12,
    D3DFMT_LIN_X1R5G5B5=0x1C,D3DFMT_LIN_A4R4G4B4=0x1D,D3DFMT_LIN_X8R8G8B8=0x1E,
    D3DFMT_LIN_R6G5B5=0x37,D3DFMT_LIN_R5G5B5A1=0x3D,D3DFMT_LIN_R4G4B4A4=0x3E,
    D3DFMT_LIN_A8B8G8R8=0x3F,D3DFMT_LIN_B8G8R8A8=0x40,D3DFMT_LIN_R8G8B8A8=0x41
};
static constexpr HRESULT S_OK=0,E_INVALIDARG=HRESULT(0x80070057u);
static inline bool FAILED(HRESULT value){return value<0;}
#ifndef __stdcall
#define __stdcall
#endif
// La libreria originale è release: _ASSERTE non valuta gli argomenti.
// IsValidCoding è diagnostica S3 assente dall'oggetto originale.
#define _ASSERTE(x) ((void)0)
