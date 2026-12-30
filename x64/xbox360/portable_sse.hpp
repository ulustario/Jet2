#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <fenv.h>

// Compatibilita' scalare SSE usata dalle overlay x64 gia' ricostruite.
// Le lane sono numerate per indice logico (0 = primo float), non per ordine
// dei byte. I buffer sono in endian NATIVO; i file Xbox si decodificano prima.
namespace jet2::xbox360::sse {
struct alignas(16) Vec { float lane[4]; };
struct alignas(8) Pair { unsigned char bytes[8]; };
static_assert(sizeof(Vec)==16 && sizeof(Pair)==8, "SSE lane size");

constexpr Vec zero() { return {{0,0,0,0}}; }
constexpr Vec set1(float f) { return {{f,f,f,f}}; }
constexpr Vec setss(float f) { return {{f,0,0,0}}; }
constexpr Vec setr(float a,float b,float c,float d) { return {{a,b,c,d}}; }
static inline Vec load(const float* p) { Vec v; memcpy(&v,p,16); return v; }
static inline void store(float* p,Vec v) { memcpy(p,&v,16); }
static inline void storess(float* p,Vec v) { memcpy(p,&v.lane[0],4); }
// Pi store/load mantengono i bit, inclusi NaN payload o parole di colore.
static inline Vec loadl(Vec a,const Pair* p) { memcpy(&a.lane[0],p,8);return a; }
static inline Vec loadh(Vec a,const Pair* p) { memcpy(&a.lane[2],p,8);return a; }
static inline void storel(Pair* p,Vec a) { memcpy(p,&a.lane[0],8); }
static inline void storeh(Pair* p,Vec a) { memcpy(p,&a.lane[2],8); }
constexpr Vec add(Vec a,Vec b) { return {{a.lane[0]+b.lane[0],a.lane[1]+b.lane[1],a.lane[2]+b.lane[2],a.lane[3]+b.lane[3]}}; }
constexpr Vec sub(Vec a,Vec b) { return {{a.lane[0]-b.lane[0],a.lane[1]-b.lane[1],a.lane[2]-b.lane[2],a.lane[3]-b.lane[3]}}; }
constexpr Vec mul(Vec a,Vec b) { return {{a.lane[0]*b.lane[0],a.lane[1]*b.lane[1],a.lane[2]*b.lane[2],a.lane[3]*b.lane[3]}}; }
constexpr Vec mulss(Vec a,Vec b) { a.lane[0]*=b.lane[0];return a; }
constexpr Vec shuffle(Vec a,Vec b,int imm) { return {{a.lane[imm&3],a.lane[(imm>>2)&3],b.lane[(imm>>4)&3],b.lane[(imm>>6)&3]}}; }
constexpr Vec unpacklo(Vec a,Vec b) { return {{a.lane[0],b.lane[0],a.lane[1],b.lane[1]}}; }
constexpr Vec movess(Vec a,Vec b) { a.lane[0]=b.lane[0];return a; }
constexpr float low(Vec a) { return a.lane[0]; }
// MINSS/MAXSS SSE restituiscono il SECONDO operando se uguali o
// se uno dei due e' NaN (incluse le due rappresentazioni di zero).
constexpr Vec minss(Vec a,Vec b) { a.lane[0]=a.lane[0]<b.lane[0]?a.lane[0]:b.lane[0];return a; }
constexpr Vec maxss(Vec a,Vec b) { a.lane[0]=a.lane[0]>b.lane[0]?a.lane[0]:b.lane[0];return a; }
static inline Vec sqrtss(Vec a) { a.lane[0]=sqrtf(a.lane[0]);return a; }
static inline int32_t truncate(Vec a) {
    const float f=a.lane[0];
    if (!(f>=-2147483648.0f && f<2147483648.0f)) return INT32_MIN;
    return static_cast<int32_t>(f);
}
static inline int32_t round(Vec a) {
    // nearbyintf usa il modo dinamico del target come CVTSS2SI; controlla
    // il risultato prima del cast, altrimenti NaN/overflow sarebbe UB.
    const float f=a.lane[0];
    if (!(f>=-2147483648.0f && f<2147483648.0f)) return INT32_MIN;
    return truncate(setss(nearbyintf(f)));
}
static inline unsigned mxcsr_rounding() {
    // L'unico consumer (CurveBase::InitKeys) testa i bit 13/14.
    // Nessuna emulazione di flag eccezioni/DAZ/FTZ.
    switch(fegetround()) {
        case FE_DOWNWARD: return 0x2000;
        case FE_UPWARD: return 0x4000;
        case FE_TOWARDZERO: return 0x6000;
        default: return 0;
    }
}
} // namespace jet2::xbox360::sse
