#pragma once
#include <array>
#include <cstdint>
// ADX diagnostico: stereo 48 kHz, impulsi isolati e silenzio, nessuna musica.
namespace adx_fixture {
constexpr unsigned rate=48000, channels=2, samples=48000, frameBytes=18, frameSamples=32;
constexpr unsigned headerBytes=52, footerBytes=18, frames=samples/frameSamples;
constexpr unsigned size=headerBytes+frames*channels*frameBytes+footerBytes;
constexpr auto bytes() {
    std::array<std::uint8_t,size> b{};
    auto put16=[&](unsigned p,unsigned v) {
        b[p]=std::uint8_t(v>>8); b[p+1]=std::uint8_t(v);
    };
    auto put32=[&](unsigned p,unsigned v) {
        put16(p,v>>16); put16(p+2,v);
    };
    put16(0,0x8000); put16(2,headerBytes-4);
    b[4]=3; b[5]=frameBytes; b[6]=4; b[7]=channels;
    put32(8,rate); put32(12,samples); put16(16,500);
    b[18]=3; // versione ADX non cifrata
    constexpr char signature[]="(c)CRI";
    for(unsigned i=0;i<6;++i)b[headerBytes-6+i]=signature[i];
    for(unsigned i=0;i<frames;++i) {
        if(i%97!=0)continue;
        const unsigned p=headerBytes+i*channels*frameBytes;
        put16(p,1); put16(p+frameBytes,1);
        b[p+2]=0x1f; b[p+frameBytes+2]=0xf1;
    }
    const unsigned footer=size-footerBytes;
    put16(footer,0x8001); put16(footer+2,footerBytes-4);
    return b;
}
static_assert(samples%frameSamples==0);
}
