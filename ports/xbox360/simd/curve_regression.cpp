// Invoca l'overlay LinearCurve.cpp esistente, non una riscrittura del motore.
// I soli tipi mock riproducono le firme dei tipi del gioco.
#include <cstdint>
#include <cstddef>
#include <cassert>
#include <cstdio>
#include <cstring>
#define JET2_XBOX360_SIMD_TEST
#ifdef __fastcall
#undef __fastcall
#endif
#define __fastcall
#ifdef __cdecl
#undef __cdecl
#endif
#define __cdecl
using BYTE=unsigned char;
using DWORD=uint32_t;
using INT_PTR=std::intptr_t;
using ULONGLONG=uint64_t;
struct CurveKeys {float* weights; int last; BYTE* first; unsigned stride; BYTE *key0,*key1,*key2,*key3;};
#include "../../../x64/MUSASHI/LinearCurve.cpp"
int run_curve_regression() {
    float table[4][4]={{0,1,2,3},{4,5,6,7},{8,9,10,11},{12,13,14,15}};
    float out[4]{};
    float weights[256*4]{}; weights[127*4+0]=0.25f; weights[127*4+1]=0.25f;
    weights[127*4+2]=0.25f; weights[127*4+3]=0.25f;
    CurveKeys k{weights,3,reinterpret_cast<BYTE*>(table),16,nullptr,nullptr,nullptr,nullptr};
    SetCurrentSegment(&k,1);
    InterpolateLinear(&k,out,0); assert(memcmp(out,table[1],16)==0);
    InterpolateLinear(&k,out,1); assert(memcmp(out,table[2],16)==0);
    InterpolateLinear(&k,out,0.5f); for(int i=0;i<4;i++)assert(out[i]==6+i);
    SetCubicSegment(&k,1);InterpolateCubic(&k,out,0.5f);for(int i=0;i<4;i++)assert(out[i]==6+i);
    CopyLastKey(out,&k);assert(memcmp(out,table[3],16)==0);
    CopyVector16(out,table[0]);assert(memcmp(out,table[0],16)==0);
    std::puts("SIMD CURVE PASS: actual Jet2 overlay endpoints, linear, cubic, last/copy");
    return 0;
}
#ifndef JET2_INTEGRATED_CURVE_TEST
int main() { return run_curve_regression(); }
#endif
