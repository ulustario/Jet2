#pragma once
// Solo fixture per le prove matematiche, NON header del target di gioco.
#include "../matrix_fixture/xtl.h"
#include <stdlib.h>
using BOOL=int32_t;
using BYTE=unsigned char;
using UINT=uint32_t;
using FLOAT=float;
constexpr BOOL TRUE=1, FALSE=0;
constexpr DWORD MEM_COMMIT=0x1000, MEM_RESERVE=0x2000, MEM_RELEASE=0x8000, PAGE_READWRITE=4;
constexpr HRESULT S_OK=0, ERROR_SUCCESS=0, E_OUTOFMEMORY=static_cast<int32_t>(0x8007000e),
    E_FAIL=static_cast<int32_t>(0x80004005), E_UNEXPECTED=static_cast<int32_t>(0x8000ffff);
extern bool jet2_math_fail_alloc;
inline void* VirtualAlloc(void*, size_t bytes, DWORD, DWORD){
    return jet2_math_fail_alloc ? nullptr : calloc(1,bytes);
}
inline BOOL VirtualFree(void* p,size_t,DWORD){ free(p); return TRUE; }
