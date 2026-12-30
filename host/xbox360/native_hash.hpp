#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace jet2::xbox360::graphics {

// Prodotto 64x64 -> 128 in quattro prodotti 32x32; nessuna dipendenza da __int128.
inline uint64_t fold_product(uint64_t a, uint64_t b) {
    constexpr uint64_t mask = 0xffffffffull;
    const uint64_t a0 = a & mask, a1 = a >> 32;
    const uint64_t b0 = b & mask, b1 = b >> 32;
    const uint64_t l = a0*b0, m = a1*b0 + (l >> 32);
    const uint64_t n = a0*b1 + (m & mask);
    const uint64_t hi = a1*b1 + (m >> 32) + (n >> 32);
    const uint64_t lo = (n << 32) | (l & mask);
    return lo ^ hi;
}

// Identica ricorrenza a HashBytes in host/device.cpp, usando parole native
// caricate con memcpy anche su buffer disallineati.
inline uint64_t hash_bytes(const void* data, size_t bytes) {
    const auto* p = static_cast<const uint8_t*>(data);
    constexpr uint64_t A=0x9E3779B97F4A7C15ull, B=0xD6E8FEB86659FD93ull;
    if (bytes < 64) {
        uint64_t w[8]={};
        if(bytes) std::memcpy(w,p,bytes);
        return fold_product(fold_product(w[0]^A,w[1]^B)^w[4]^bytes,
                            fold_product(w[2]^B,w[3]^A)^w[5]) ^ fold_product(w[6]^A,w[7]^B);
    }
    uint64_t sum[8]={A^bytes,0xC2B2AE3D27D4EB4Full,0x165667B19E3779F9ull,0x27D4EB2F165667C5ull,
                    0x9FB21C651E98DF25ull,B,0xFF51AFD7ED558CCDull,0xC4CEB9FE1A85EC53ull};
    uint64_t key[8]={0xBE4BA423396CFEB8ull,0x1CAD21F72C81017Cull,0xDB979083E96DD4DEull,0x1F67B3B7A4A44072ull,
                    0x78E5C0CC4EE679CBull,0x2172FFCC7DD05A82ull,0x8E2443F7744608B8ull,0x4C263A81E69035E0ull};
    const auto step=[&](const uint8_t* at) {
        uint64_t w[8]; std::memcpy(w,at,sizeof w);
        for(unsigned i=0;i<8;i++) {
            const uint64_t k=w[i]^key[i];
            sum[i]+=w[i^1]+(k&0xffffffffull)*(k>>32);
            key[i]+=A;
        }
    };
    const auto* last=p+bytes-64;
    for(size_t n=1;p<last;p+=64,n++) {
        step(p);
        if(n&15)continue;
        for(unsigned i=0;i<8;i++) {
            sum[i]^=(sum[i]>>47)^key[i];
            sum[i]=(sum[i]&0xffffffffull)*0x9E3779B1ull+((sum[i]>>32)*0x9E3779B1ull<<32);
        }
    }
    step(last);
    return fold_product(fold_product(sum[0]^A,sum[1])^fold_product(sum[2]^B,sum[3]),
                        fold_product(sum[4]^B,sum[5])^fold_product(sum[6]^A,sum[7])^bytes);
}
}
