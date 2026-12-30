// Rappresentazione RIFF/WAVE del dump di diagnostica, sempre little-endian.
// Il mixer e il driver mantengono i float nativi a 48 kHz.
#pragma once
#include "audio_endian.h"
#include <limits>

namespace soundbytes {
constexpr size_t wav_header_bytes=44;
inline bool wav_header(uint8_t* out,size_t capacity,uint64_t frames,unsigned channels) {
    if (!out || capacity<wav_header_bytes || !channels || channels>8) return false;
    constexpr uint32_t rate=48000;
    const uint32_t align=channels*4;
    if (frames>(std::numeric_limits<uint32_t>::max()-36)/align) return false;
    const uint32_t bytes=static_cast<uint32_t>(frames*align);
    std::memcpy(out,"RIFF",4);
    store_le(out+4,uint32_t(36)+bytes);
    std::memcpy(out+8,"WAVEfmt ",8);
    store_le(out+16,uint32_t(16));
    store_le(out+20,uint16_t(3)); // IEEE float
    store_le(out+22,uint16_t(channels));
    store_le(out+24,rate);
    store_le(out+28,rate*align);
    store_le(out+32,uint16_t(align));
    store_le(out+34,uint16_t(32));
    std::memcpy(out+36,"data",4);
    store_le(out+40,bytes);
    return true;
}
inline bool wav_samples(uint8_t* out,size_t capacity,const float* input,size_t count) {
    static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559);
    if(count>capacity/4) return false;
    return native_dwords_to_le(out,capacity,input,count*4);
}
} // namespace soundbytes
