// Due RIFF fittizi, uno PCM stereo con loop ed uno a 6 canali.
// Campioni costituiti soltanto da byte zero, nessun asset.
#include "../../../src/JSRF/Sound/WaveBank.hpp"
#include <cassert>
#include <cstring>

namespace bk=jet2::xbox360::bank;
namespace d=jet2::xbox360::disc;
static void u32(uint8_t* p,size_t size,size_t at,uint32_t v) { assert(d::Writer(p,size).integer(at,d::Order::Little,v)); }
static void u16(uint8_t* p,size_t size,size_t at,uint16_t v) { assert(d::Writer(p,size).integer(at,d::Order::Little,v)); }
static size_t wave(uint8_t* p,size_t capacity,uint16_t channels,bool loop) {
    const uint32_t data=uint32_t(channels)*2;
    const size_t total=44+data+(loop?68:0);
    assert(total<=capacity);
    std::memset(p,0,total);
    std::memcpy(p,"RIFF",4); u32(p,total,4,uint32_t(total-8));
    std::memcpy(p+8,"WAVEfmt ",8);u32(p,total,16,16);
    u16(p,total,20,1);u16(p,total,22,channels);u32(p,total,24,48000);
    u32(p,total,28,48000u*data);u16(p,total,32,uint16_t(data));u16(p,total,34,16);
    std::memcpy(p+36,"data",4);u32(p,total,40,data);
    if(loop) {
        const size_t at=44+data;
        std::memcpy(p+at,"smpl",4);u32(p,total,at+4,60);
        u32(p,total,at+8+28,1);u32(p,total,at+8+44,100);u32(p,total,at+8+48,200);
    }
    return total;
}
int main() {
    uint8_t bytes[512]{},original[512]{};
    u32(bytes,sizeof bytes,4,2);
    const size_t first=16, size1=wave(bytes+first+16,sizeof bytes-first-16,2,true);
    const size_t second=first+16+size1;
    const size_t size2=wave(bytes+second+16,sizeof bytes-second-16,6,false);
    const size_t length=second+16+size2;
    u32(bytes,sizeof bytes,first+4,uint32_t(second));u32(bytes,sizeof bytes,first+8,uint32_t(size1));
    u32(bytes,sizeof bytes,second+4,0);u32(bytes,sizeof bytes,second+8,uint32_t(size2));
    std::memcpy(original,bytes,sizeof bytes);
    bk::WaveEntry entries[2]{};
    uint32_t count=0;
    assert(bk::parse(bytes,length,entries,2,count) && count==2);
    assert(entries[0].fileAt==first+16 && entries[0].bytes==size1 && entries[0].tag==1);
    assert(entries[0].channels==2 && entries[0].rate==48000 && entries[0].bits==16);
    assert(entries[0].loop && entries[0].loopStart==100 && entries[0].loopEnd==200);
    assert(entries[1].fileAt==second+16 && entries[1].bytes==size2 && entries[1].channels==6);
    assert(!entries[1].loop && entries[1].rate==48000);
    assert(std::memcmp(bytes,original,sizeof bytes)==0);
    assert(!bk::parse(bytes,length-1,entries,2,count));
    assert(!bk::parse(bytes,length,entries,1,count));
    u32(bytes,sizeof bytes,first+4,first); assert(!bk::parse(bytes,length,entries,2,count));
    std::memcpy(bytes,original,sizeof bytes);
    u32(bytes,sizeof bytes,first+8,0xffffffff); assert(!bk::parse(bytes,length,entries,2,count));
    std::memcpy(bytes,original,sizeof bytes);
    u32(bytes,sizeof bytes,first+16+4,0xffffffff); assert(!bk::parse(bytes,length,entries,2,count));
    assert(bk::remaining(bytes,sizeof bytes,bytes+112)==sizeof bytes-112);
    assert(bk::remaining(bytes,sizeof bytes,bytes+sizeof bytes)==0);
    return 0;
}
