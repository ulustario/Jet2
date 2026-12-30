#include "../../../host/xbox360/native_hash.hpp"
#include <cassert>
#include <cstdio>

int jet2_native_hash_regression(){
    using namespace jet2::xbox360::graphics;
    assert(fold_product(0,~uint64_t(0))==0);
    assert(fold_product(~uint64_t(0),~uint64_t(0))==~uint64_t(0));
#if defined(__SIZEOF_INT128__)
    uint64_t a=0xcafef00d1234abcdull,b=0x9e3779b97f4a7c15ull;
    for(unsigned i=0;i<10000;i++){
        a=a*6364136223846793005ull+1;b=b*2862933555777941757ull+3037000493ull;
        unsigned __int128 r=(unsigned __int128)a*b;
        assert(fold_product(a,b)==(uint64_t(r)^uint64_t(r>>64)));
    }
#endif
    const uint16_t order=1;
    const bool big=*reinterpret_cast<const uint8_t*>(&order)==0;
    uint8_t data[4099];for(unsigned i=0;i<sizeof data;i++)data[i]=uint8_t(i*73+19);
    struct Fixture{size_t count;uint64_t le,be;};
    const Fixture fixtures[]={
    {0,0x684534aa85c75d10ull,0x684534aa85c75d10ull},
    {1,0xff59c466ae3905e4ull,0x86be8ba6d5eb605ull},
    {7,0xa64a1f2365a92a3ull,0x86738224fffeea10ull},
    {8,0x140a8816898a24b4ull,0xba8f50cc053da3a1ull},
    {15,0x2de4ed42dfec5262ull,0xb6e21f1d0d2a45e9ull},
    {32,0xa3ba0b71cc4cb076ull,0x4287f33491c3c779ull},
    {63,0xdad05d18300fc69full,0x6ca329ae73db140eull},
    {64,0x4549e5bbee654f34ull,0xd221c74b76d7365ull},
    {65,0x1f772fe77aa5abcdull,0x58afaf5e48da12b3ull},
    {127,0x5906df3f3f0227aeull,0xc1c5751062017e46ull},
    {128,0x166ce56e9de7aba8ull,0x9045f6739304b605ull},
    {1024,0xb27578f85440b88eull,0xb0da16931658b412ull},
    {1025,0x85a4bfb892b88258ull,0x3054ce25c3e965abull},
    {2049,0x8b9a97cf2b999419ull,0xb1ceab65dcb23aebull},
    {4096,0x14834c2f07286a8full,0x777f696dfeb35043ull},
    };
    for(const auto& f:fixtures)
        assert(hash_bytes(data+1,f.count)==(big?f.be:f.le));
    std::puts("JET2_NATIVE_HASH PASS");
    return 0;
}
#ifndef JET2_NATIVE_HASH_TEST_NO_MAIN
int main(){return jet2_native_hash_regression();}
#endif
