// Metadati RIFF/WAVE del disco. Non tocca payload PCM o ADPCM.
#pragma once
#include "../JSRF/Files/Xbox360Disc.hpp"

namespace jet2::xbox360::wave {
namespace disc=jet2::xbox360::disc;
template<class T> inline bool native_field(void* bytes,size_t size,size_t at) {
    T value{};
    if(!disc::View(bytes,size).integer(at,disc::Order::Little,value)) return false;
    std::memcpy(static_cast<uint8_t*>(bytes)+at,&value,sizeof value);
    return true;
}
inline bool chunk_header(void* bytes,size_t size) {
    if(!bytes || size<8) return false;
    return native_field<uint32_t>(bytes,size,0) && native_field<uint32_t>(bytes,size,4);
}
inline bool fourcc(void* bytes,size_t size) {
    if(!bytes || size<4) return false;
    return native_field<uint32_t>(bytes,size,0);
}
// WAVEFORMATEX e packed: 16 byte PCM base, cbSize opzionale a offset 16.
// Normalizziamo solo i campi numerici noti, non interpretiamo estensioni arbitrarie.
inline bool format(void* bytes,size_t size) {
    if(!bytes || size<16 || size==17) return false;
    disc::View view(bytes,size);
    uint16_t tag{},extra{};
    if(!view.le16(0,tag)) return false;
    if(size>=18 && (!view.le16(16,extra) || extra>size-18)) return false;
    if(tag==0x69 && extra && extra<2) return false;
    if(!native_field<uint16_t>(bytes,size,0) || !native_field<uint16_t>(bytes,size,2) ||
       !native_field<uint32_t>(bytes,size,4) || !native_field<uint32_t>(bytes,size,8) ||
       !native_field<uint16_t>(bytes,size,12) || !native_field<uint16_t>(bytes,size,14)) return false;
    if(size>=18 && !native_field<uint16_t>(bytes,size,16)) return false;
    // Primo campo extra della struttura XBOXADPCMWAVEFORMAT: samples/block.
    if(tag==0x69 && extra>=2 && !native_field<uint16_t>(bytes,size,18)) return false;
    return true;
}
inline bool sampler_loop(void* bytes,size_t size) {
    // Solo i due campi usati da CWave::Open: start/end del primo loop smpl.
    if(!bytes || size<60) return false;
    return native_field<uint32_t>(bytes,size,44) && native_field<uint32_t>(bytes,size,48);
}
} // namespace jet2::xbox360::wave
