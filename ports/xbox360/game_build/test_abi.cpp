#include "xtl_abi.hpp"
#include <cstdint>
#include <cstring>
#ifdef JET2_CORE_HOST
#include <cstdio>
#else
extern "C" void jet2_core_log(const char*);
#endif

// XSDK: in modalità PPC32 le forme record su GPR64 (mr., or., rldicl.)
// storicamente consideravano solo il word basso. Il toolchain fissato al
// 25/12/2026 deve generare confronti realmente 64 bit. Evitare folding o
// cloning dei test: i valori provengono da input volatile, le funzioni
// compilano al normale livello di ottimizzazione del core.
#if defined(__GNUC__) && !defined(__clang__)
#define JET2_ABI_NOINLINE __attribute__((noipa))
#else
#define JET2_ABI_NOINLINE __attribute__((noinline))
#endif
extern "C" JET2_ABI_NOINLINE int jet2_abi_u64_nonzero(std::uint64_t v){
    return v!=0;
}
extern "C" JET2_ABI_NOINLINE int jet2_abi_u64_mask(std::uint64_t v,std::uint64_t mask){
    return (v&mask)!=0;
}
extern "C" JET2_ABI_NOINLINE int jet2_abi_u64_shift(std::uint64_t v,unsigned shift){
    return (v<<shift)!=0;
}
extern "C" JET2_ABI_NOINLINE int jet2_abi_i64_sign(std::int64_t v){
    return v<0?-1:v>0?1:0;
}
extern "C" JET2_ABI_NOINLINE int jet2_abi_i64_compare(std::int64_t a,std::int64_t b){
    return a<b?-1:a>b?1:0;
}
extern "C" JET2_ABI_NOINLINE int jet2_abi_u64_compare(std::uint64_t a,std::uint64_t b){
    return a<b?-1:a>b?1:0;
}
extern "C" JET2_ABI_NOINLINE std::uint64_t jet2_abi_double_bits(double value){
    std::uint64_t bits;
    static_assert(sizeof bits==sizeof value,"double IEEE binary64");
    std::memcpy(&bits,&value,sizeof bits);
    return bits;
}
#undef JET2_ABI_NOINLINE

static int test_xsdk_64bit_compare(){
    // Ordinati senza calcoli 64-bit nel riferimento: il rank signed
    // è esplicito, non usa lo stesso confronto che vogliamo provare.
    static volatile std::uint64_t values[]={
        0x0000000000000000ULL,0x0000000000000001ULL,
        0x0000000080000000ULL,0x0000000100000000ULL,
        0x0000000100000001ULL,0x7fffffff00000000ULL,
        0x8000000000000000ULL,0x8000000080000000ULL,
        0xffffffff00000000ULL,0xffffffffffffffffULL};
    static constexpr int signs[]={0,1,1,1,1,1,-1,-1,-1,-1};
    static constexpr int signedRank[]={4,5,6,7,8,9,0,1,2,3};
    constexpr unsigned n=sizeof values/sizeof values[0];
    for(unsigned a=0;a<n;++a){
        const std::uint64_t bits=values[a];
        std::int64_t sa;std::memcpy(&sa,&bits,sizeof sa);
        if(jet2_abi_u64_nonzero(bits)!=(a!=0)||jet2_abi_i64_sign(sa)!=signs[a])return 8;
        for(unsigned b=0;b<n;++b){
            const std::uint64_t rhs=values[b];
            std::int64_t sb;std::memcpy(&sb,&rhs,sizeof sb);
            const int expectedU=a<b?-1:a>b?1:0;
            const int expectedS=signedRank[a]<signedRank[b]?-1:signedRank[a]>signedRank[b]?1:0;
            if(jet2_abi_u64_compare(bits,rhs)!=expectedU||
               jet2_abi_i64_compare(sa,sb)!=expectedS)return 9;
        }
    }
    // I casi maschera/shift costringono il risultato non nullo a vivere
    // solo nei bit alti. 0x80000000 è positivo come int64_t.
    if(!jet2_abi_u64_mask(values[4],values[3])||
       !jet2_abi_u64_mask(values[7],values[6])||
        jet2_abi_u64_mask(values[2],values[6])||
       !jet2_abi_u64_shift(values[1],32)||
       !jet2_abi_u64_shift(values[1],63)||
        jet2_abi_u64_shift(values[6],1))return 10;
    static volatile double doubles[]={0.0,-0.0,1.0,-1.0,2.0,-2.0};
    static constexpr std::uint64_t doubleBits[]={0,0x8000000000000000ULL,
        0x3ff0000000000000ULL,0xbff0000000000000ULL,
        0x4000000000000000ULL,0xc000000000000000ULL};
    for(unsigned i=0;i<sizeof doubles/sizeof doubles[0];++i){
        std::uint64_t bits=jet2_abi_double_bits(doubles[i]);
        if(jet2_abi_u64_compare(bits,doubleBits[i])!=0||
           jet2_abi_u64_nonzero(bits)!=(i!=0))return 11;
    }
#ifdef JET2_CORE_HOST
    std::puts("JET2_XSDK_64BIT_COMPARE PASS");
#else
    jet2_core_log("JET2_XSDK_64BIT_COMPARE PASS");
#endif
    return 0;
}
struct TestUnknown final : IUnknown {
    ULONG references=1;
    HRESULT QueryInterface(const IID& id, void** object) override {
        if (!object) return E_INVALIDARG;
        *object=nullptr;
        if (!IsEqualGUID(id,IID_IUnknown)) return E_NOINTERFACE;
        *object=static_cast<IUnknown*>(this); AddRef();
        return S_OK;
    }
    ULONG AddRef() override { return ++references; }
    ULONG Release() override { return --references; }
};
int test_abi() {
    LARGE_INTEGER i{};
    volatile std::uint64_t pattern=0x8123456789abcdefULL;
    i.QuadPart=static_cast<LONGLONG>(pattern);
    if (i.LowPart!=0x89abcdef || i.u.HighPart>=0 || static_cast<DWORD>(i.u.HighPart)!=0x81234567) return 1;
    i.u.HighPart=-2; i.u.LowPart=3;
    if (i.QuadPart!=-8589934589LL) return 2;
    ULARGE_INTEGER u{};
    u.QuadPart=pattern;
    if (u.u.HighPart!=0x81234567 || u.u.LowPart!=0x89abcdef) return 3;
    u.u.HighPart=0x12345678; u.u.LowPart=0xdeadbeef;
    if (u.QuadPart!=0x12345678deadbeefULL) return 4;
    if (IsEqualGUID(IID_IUnknown,GUID_NULL) || !IsEqualGUID(IID_IUnknown,IID{0,0,0,{0xc0,0,0,0,0,0,0,0x46}})) return 5;
    TestUnknown impl;
    IUnknown* iface=&impl;
    void* out=nullptr;
    if (iface->QueryInterface(IID_IUnknown,&out)!=S_OK || out!=iface || impl.references!=2) return 6;
    if (iface->QueryInterface(GUID_NULL,&out)!=E_NOINTERFACE || out!=nullptr || iface->Release()!=1) return 7;
    return test_xsdk_64bit_compare();
}
