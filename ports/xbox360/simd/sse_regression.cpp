// Confronto differenziale con SSE nativa, solo host x86/x64.
// Il file non include lo shim xmmintrin.h del target.
#include "../../../x64/xbox360/portable_sse.hpp"
#include <xmmintrin.h>
#include <cassert>
#include <cstdio>
#include <utility>
#include <limits>
#include <initializer_list>
using namespace jet2::xbox360::sse;
static uint32_t bits(float v){uint32_t u;memcpy(&u,&v,4);return u;}
static float frombits(uint32_t u){float f;memcpy(&f,&u,4);return f;}
static void same(Vec v,__m128 native) {
    float x[4]; _mm_storeu_ps(x,native);
    for(int i=0;i<4;i++)assert(bits(v.lane[i])==bits(x[i]));
}
template<size_t... I> static void all_shuffle(std::index_sequence<I...>) {
    const Vec a=setr(1,2,3,4),b=setr(5,6,7,8);
    const auto na=_mm_setr_ps(1,2,3,4),nb=_mm_setr_ps(5,6,7,8);
    (same(shuffle(a,b,int(I)),_mm_shuffle_ps(na,nb,int(I))),...);
}
static_assert(shuffle(setr(1,2,3,4),setr(5,6,7,8),0x1B).lane[0]==4);
static_assert(unpacklo(setr(1,2,3,4),setr(5,6,7,8)).lane[3]==6);
static_assert(add(mul(set1(2),setr(1,2,3,4)),setss(5)).lane[0]==7);
int main(){
    all_shuffle(std::make_index_sequence<256>{});
    Vec a=setr(1,-2,3,-4),b=setr(5,6,-7,8);
    auto na=_mm_setr_ps(1,-2,3,-4),nb=_mm_setr_ps(5,6,-7,8);
    same(add(a,b),_mm_add_ps(na,nb));same(sub(a,b),_mm_sub_ps(na,nb));
    same(mul(a,b),_mm_mul_ps(na,nb));same(mulss(a,b),_mm_mul_ss(na,nb));
    same(movess(a,b),_mm_move_ss(na,nb));same(unpacklo(a,b),_mm_unpacklo_ps(na,nb));
    same(sqrtss(a),_mm_sqrt_ss(na));
    const float samples[]={0.0f,-0.0f,1.0f,-1.0f,frombits(0x7FC00123),frombits(0xFFC00456)};
    for(float x:samples)for(float y:samples){
        same(minss(setss(x),setss(y)),_mm_min_ss(_mm_set_ss(x),_mm_set_ss(y)));
        same(maxss(setss(x),setss(y)),_mm_max_ss(_mm_set_ss(x),_mm_set_ss(y)));
    }
    alignas(16) unsigned char blob[34]{}; // acceso non allineato e parole non necessariamente float
    const uint32_t words[]={0x12345678,0x7FC00123,0x80000000,0xFEDCBA98};
    memcpy(blob+1,words,16);
    Vec loaded=load(reinterpret_cast<const float*>(blob+1));
    store(reinterpret_cast<float*>(blob+17),loaded);
    assert(memcmp(blob+1,blob+17,16)==0);
    auto half=loadh(loadl(zero(),reinterpret_cast<const Pair*>(blob+1)),reinterpret_cast<const Pair*>(blob+9));
    memset(blob+17,0,16);
    storel(reinterpret_cast<Pair*>(blob+17),half);
    storeh(reinterpret_cast<Pair*>(blob+25),half);
    assert(memcmp(blob+1,blob+17,16)==0);
    const int old=fegetround();
    const float vals[]={-2147483648.0f,2147483520.0f,2147483648.0f,-2147483904.0f,
        -2.5f,-1.5f,-0.5f,0.5f,1.5f,2.5f,frombits(0x7F800000),frombits(0x7FC00001)};
    for(int mode:{FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO}){
        assert(fesetround(mode)==0);assert((mxcsr_rounding()&0x6000)==(_mm_getcsr()&0x6000));
        for(volatile float f:vals) {
            assert(truncate(setss(f))==_mm_cvttss_si32(_mm_set_ss(f)));
            assert(jet2::xbox360::sse::round(setss(f))==_mm_cvtss_si32(_mm_set_ss(f)));
        }
    }
    assert(fesetround(old)==0);
    std::puts("SIMD SSE PASS: all 256 lane shuffles, native arithmetic, NaN and signed zero, unaligned bit copies, rounding");
}
