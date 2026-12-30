// Solo intestazioni fittizie, nessun campione o asset.
#include "../../../src/MUSASHI/WaveEndian.hpp"
#include <cassert>
#include <cstring>

template<class T> T get(const uint8_t* src) { T v{}; std::memcpy(&v,src,sizeof v); return v; }
int main() {
    using namespace jet2::xbox360::wave;
    uint8_t chunk[]={ 'R','I','F','F', 0x78,0x56,0x34,0x12 };
    assert(!chunk_header(chunk,7) && chunk_header(chunk,8));
    assert(get<uint32_t>(chunk)==0x46464952 && get<uint32_t>(chunk+4)==0x12345678);
    uint8_t type[]={'W','A','V','E'};
    assert(fourcc(type,4) && get<uint32_t>(type)==0x45564157);
    uint8_t pcm[]={1,0,2,0,0x80,0xbb,0,0,0,0xee,2,0,4,0,16,0};
    assert(format(pcm,16));
    assert(get<uint16_t>(pcm)==1 && get<uint16_t>(pcm+2)==2);
    assert(get<uint32_t>(pcm+4)==48000 && get<uint32_t>(pcm+8)==192000);
    assert(get<uint16_t>(pcm+12)==4 && get<uint16_t>(pcm+14)==16);
    uint8_t adpcm[]={0x69,0,1,0,0x22,0x56,0,0,0,0,0,0,36,0,4,0,2,0,64,0};
    uint8_t bad[sizeof adpcm]; std::memcpy(bad,adpcm,sizeof bad);
    bad[16]=3; assert(!format(bad,sizeof bad) && bad[16]==3);
    assert(format(adpcm,sizeof adpcm) && get<uint16_t>(adpcm+18)==64);
    uint8_t sampler[60]{};
    sampler[44]=0x78; sampler[45]=0x56; sampler[48]=0x32; sampler[49]=0x10;
    assert(!sampler_loop(sampler,59) && sampler_loop(sampler,60));
    assert(get<uint32_t>(sampler+44)==0x5678 && get<uint32_t>(sampler+48)==0x1032);
    return 0;
}
