// Dati numerici sintetici, nessun contenuto musicale.
#include "../../../host/audio_wav.h"
#include <cassert>
#include <cstring>

int main() {
    using namespace soundbytes;
    uint8_t bytes[44]{};
    assert(wav_header(bytes,sizeof bytes,480,2));
    assert(std::memcmp(bytes,"RIFF",4)==0 && std::memcmp(bytes+8,"WAVEfmt ",8)==0);
    assert(load_le<uint32_t>(bytes+4)==3876 && load_le<uint32_t>(bytes+16)==16);
    assert(load_le<uint16_t>(bytes+20)==3 && load_le<uint16_t>(bytes+22)==2);
    assert(load_le<uint32_t>(bytes+24)==48000 && load_le<uint32_t>(bytes+28)==384000);
    assert(load_le<uint16_t>(bytes+32)==8 && load_le<uint16_t>(bytes+34)==32);
    assert(std::memcmp(bytes+36,"data",4)==0 && load_le<uint32_t>(bytes+40)==3840);
    assert(wav_header(bytes,sizeof bytes,480,6) && load_le<uint32_t>(bytes+40)==11520);
    const auto old=bytes[0];
    assert(!wav_header(bytes,sizeof bytes,UINT64_MAX,6) && bytes[0]==old);
    assert(!wav_header(bytes,43,1,2) && !wav_header(bytes,sizeof bytes,0,0));
    const float samples[]={0.0f,1.0f,-1.0f,0.5f};
    const uint8_t expected[]={0,0,0,0,0,0,0x80,0x3f,0,0,0x80,0xbf,0,0,0,0x3f};
    assert(wav_samples(bytes,sizeof bytes,samples,4));
    assert(std::memcmp(bytes,expected,sizeof expected)==0);
    assert(!wav_samples(bytes,15,samples,4));
    return 0;
}
