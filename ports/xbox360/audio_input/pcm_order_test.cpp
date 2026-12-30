// Campioni numerici sintetici: distinguere RAM nativa e memoria file LE.
#include "../../../host/audio_pcm.h"
#include <cassert>
#include <cstring>

int main() {
    using namespace soundbytes;
    const int16_t native[]={-32768,-257,-1,0,1,256,32767};
    const uint8_t little[]={0x00,0x80,0xff,0xfe,0xff,0xff,0,0,1,0,0,1,0xff,0x7f};
    uint8_t unaligned[sizeof native+1];
    std::memcpy(unaligned+1,native,sizeof native);
    for(size_t i=0;i<sizeof native/sizeof native[0];++i) {
        assert(pcm16(little+2*i,Pcm16Order::DiscLittle)==native[i]);
        assert(pcm16(unaligned+1+2*i,Pcm16Order::Native)==native[i]);
    }
    assert(pcm16_unit(little,Pcm16Order::DiscLittle)==-1.0f);
    assert(pcm16_unit(little+10,Pcm16Order::DiscLittle)==1.0f/128.0f);
    assert(pcm16_unit(unaligned+1,Pcm16Order::Native)==-1.0f);
    return 0;
}
