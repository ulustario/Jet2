#pragma once
// Questa directory viene inclusa esclusivamente dal target Xbox 360.
// Nessun override delle implementazioni x86 o sse2neon su desktop.
#include <stdint.h>
// Il target xsdk può non dichiarare i consueti alias __powerpc__/__ppc__.
// L'abilitazione esplicita richiede comunque ABI a 32 bit e big-endian.
#if !defined(JET2_XBOX360_SIMD_TEST)
#if !defined(JET2_XBOX360_TARGET) && !defined(__powerpc__) && !defined(__ppc__)
#error "SSE shim solo per PPC Xbox 360 (o test host esplicito)"
#endif
#if UINTPTR_MAX != UINT32_MAX || !defined(__BYTE_ORDER__) || __BYTE_ORDER__ != __ORDER_BIG_ENDIAN__
#error "SSE shim nativo richiede PPC32 big-endian"
#endif
#endif
#include "portable_sse.hpp"
using __m128=jet2::xbox360::sse::Vec;
using __m64=jet2::xbox360::sse::Pair;
inline __m128 _mm_setzero_ps(){return jet2::xbox360::sse::zero();}
inline __m128 _mm_set1_ps(float f){return jet2::xbox360::sse::set1(f);}
inline __m128 _mm_set_ss(float f){return jet2::xbox360::sse::setss(f);}
inline __m128 _mm_setr_ps(float a,float b,float c,float d){return jet2::xbox360::sse::setr(a,b,c,d);}
inline __m128 _mm_load_ps(const float* p){return jet2::xbox360::sse::load(p);}
inline __m128 _mm_loadu_ps(const float* p){return jet2::xbox360::sse::load(p);}
inline void _mm_store_ps(float* p,__m128 v){jet2::xbox360::sse::store(p,v);}
inline void _mm_storeu_ps(float* p,__m128 v){jet2::xbox360::sse::store(p,v);}
inline void _mm_store_ss(float* p,__m128 v){jet2::xbox360::sse::storess(p,v);}
inline __m128 _mm_loadl_pi(__m128 v,const __m64* p){return jet2::xbox360::sse::loadl(v,p);}
inline __m128 _mm_loadh_pi(__m128 v,const __m64* p){return jet2::xbox360::sse::loadh(v,p);}
inline void _mm_storel_pi(__m64* p,__m128 v){jet2::xbox360::sse::storel(p,v);}
inline void _mm_storeh_pi(__m64* p,__m128 v){jet2::xbox360::sse::storeh(p,v);}
inline __m128 _mm_add_ps(__m128 a,__m128 b){return jet2::xbox360::sse::add(a,b);}
inline __m128 _mm_sub_ps(__m128 a,__m128 b){return jet2::xbox360::sse::sub(a,b);}
inline __m128 _mm_mul_ps(__m128 a,__m128 b){return jet2::xbox360::sse::mul(a,b);}
inline __m128 _mm_mul_ss(__m128 a,__m128 b){return jet2::xbox360::sse::mulss(a,b);}
inline __m128 _mm_shuffle_ps(__m128 a,__m128 b,int m){return jet2::xbox360::sse::shuffle(a,b,m);}
inline __m128 _mm_unpacklo_ps(__m128 a,__m128 b){return jet2::xbox360::sse::unpacklo(a,b);}
inline __m128 _mm_move_ss(__m128 a,__m128 b){return jet2::xbox360::sse::movess(a,b);}
inline float _mm_cvtss_f32(__m128 a){return jet2::xbox360::sse::low(a);}
inline __m128 _mm_min_ss(__m128 a,__m128 b){return jet2::xbox360::sse::minss(a,b);}
inline __m128 _mm_max_ss(__m128 a,__m128 b){return jet2::xbox360::sse::maxss(a,b);}
inline __m128 _mm_sqrt_ss(__m128 a){return jet2::xbox360::sse::sqrtss(a);}
inline int _mm_cvttss_si32(__m128 a){return jet2::xbox360::sse::truncate(a);}
inline int _mm_cvtt_ss2si(__m128 a){return _mm_cvttss_si32(a);}
inline int _mm_cvtss_si32(__m128 a){return jet2::xbox360::sse::round(a);}
inline int _mm_cvt_ss2si(__m128 a){return _mm_cvtss_si32(a);}
inline unsigned _mm_getcsr(){return jet2::xbox360::sse::mxcsr_rounding();}
enum { _MM_HINT_NTA=0,_MM_HINT_T2=1,_MM_HINT_T1=2,_MM_HINT_T0=3 };
inline void _mm_prefetch(const char* p,int){__builtin_prefetch(p);}
#ifndef _MM_SHUFFLE
#define _MM_SHUFFLE(z,y,x,w) (((z)<<6)|((y)<<4)|((x)<<2)|(w))
#endif
