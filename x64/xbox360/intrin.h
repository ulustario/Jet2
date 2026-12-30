#pragma once
#include "xmmintrin.h"
// Riusa gli Interlocked e __nop del port, che sono gia' C++/GCC portabili.
#if !defined(JET2_XBOX360_SIMD_TEST) && (defined(JET2_XBOX360_TARGET) || defined(__powerpc__) || defined(__ppc__))
#include "../posix/intrin.h"
// Time base monotona: non pretendere la frequenza del TSC Pentium III.
static inline uint64_t __rdtsc(){
    uint32_t hi,lo,again;
    do{
        __asm__ volatile("mftbu %0":"=r"(hi));
        __asm__ volatile("mftb %0":"=r"(lo));
        __asm__ volatile("mftbu %0":"=r"(again));
    }while(hi!=again);
    return (uint64_t(hi)<<32)|lo;
}
#elif defined(JET2_XBOX360_SIMD_TEST)
#include <time.h>
// Test host soltanto: la frequenza non va interpretata come TSC x86.
static inline uint64_t __rdtsc(){
    timespec t{}; clock_gettime(CLOCK_MONOTONIC,&t);
    return uint64_t(t.tv_sec)*1000000000+uint64_t(t.tv_nsec);
}
#endif

// Ruota i 32 bit come _rotl del guest (usata in ShadowVolumes::WriteEdge).
// Shift negativo/grande ridotto modulo 32; nessuno shift per 32.
static inline uint32_t _rotl(uint32_t value,int count){
    const unsigned n=static_cast<unsigned>(count)&31;
    return n ? (value<<n)|(value>>(32-n)) : value;
}
