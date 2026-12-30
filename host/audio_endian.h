// Confini tra rappresentazione nativa e memoria scratch MCPX/immagine Xbox LE.
// Non applicare al mix audio F32 nativo, né al PCM prodotto in RAM dal decoder.
#pragma once
#include "../src/JSRF/Files/Xbox360Disc.hpp"

namespace soundbytes {
namespace disc = jet2::xbox360::disc;

// Il chiamante ha già garantito sizeof(T) byte accessibili. View/Writer
// evitano dereferenziazioni disallineate, mantenendo lo stesso toolkit.
template<class T> inline T load_le(const void* data) {
    T value{};
    (void)disc::View(data,sizeof(T)).integer(0,disc::Order::Little,value);
    return value;
}
template<class T> inline void store_le(void* data,T value) {
    (void)disc::Writer(data,sizeof(T)).integer(0,disc::Order::Little,value);
}

// I parametri passati dalle API DirectSound sono DWORD già nativi.
// Solo la copia byte destinata alla memoria scratch del DSP va serializzata.
inline bool native_dwords_to_le(void* dst,std::size_t capacity,const void* src,std::size_t bytes) {
    if ((bytes&3)!=0 || bytes>capacity || (bytes && (!dst || !src))) return false;
    auto* out=static_cast<uint8_t*>(dst);
    const auto* in=static_cast<const uint8_t*>(src);
    for(std::size_t i=0;i<bytes;i+=4) {
        uint32_t value{};
        std::memcpy(&value,in+i,4);
        store_le(out+i,value);
    }
    return true;
}

// Il LFSR usa la parte meno significativa del registro, come il memcpy
// originale sulla Xbox LE. L'ordine non deve dipendere dal processore host.
inline bool low_le64(void* dst,uint64_t value,std::size_t bytes) {
    if(bytes>8 || (bytes && !dst)) return false;
    if(bytes) {
        uint8_t word[8];
        store_le(word,value);
        std::memcpy(dst,word,bytes);
    }
    return true;
}

inline constexpr uint32_t command_block=2048;
inline constexpr uint32_t image_code=command_block+24;
inline constexpr uint32_t scratch_image=0x8000;
struct EffectFileHeader {
    uint32_t command[6]{};
    uint32_t count=0,totalScratch=0;
    uint32_t maps[64][8]{};
    std::size_t keysAt=0;
};

// Header, descrittore e tabella delle chiavi dell'immagine originale LE.
// Nessuna lettura oltre fine buffer e nessuna aritmetica offset in overflow.
inline bool parse_effect_header(const void* bytes,std::size_t size,EffectFileHeader& result) {
    if(size<=image_code || size>scratch_image) return false;
    disc::View v(bytes,size);
    EffectFileHeader parsed{};
    for(std::size_t i=0;i<6;++i)
        if(!v.le32(command_block+i*4,parsed.command[i])) return false;
    const uint64_t descriptor64=uint64_t(image_code)+
        (uint64_t(parsed.command[1])+parsed.command[3])*4;
    if(descriptor64>size || size-descriptor64<8) return false;
    const auto descriptor=static_cast<std::size_t>(descriptor64);
    if(!v.le32(descriptor,parsed.count) || !v.le32(descriptor+4,parsed.totalScratch) ||
       !parsed.count || parsed.count>64 || parsed.totalScratch>(uint32_t(64)<<20) ||
       !v.array(descriptor+8,parsed.count,40)) return false;
    uint64_t codeBytes=uint64_t(parsed.command[1])*4;
    for(std::size_t i=0;i<parsed.count;++i) {
        for(std::size_t j=0;j<8;++j)
            if(!v.le32(descriptor+8+i*32+j*4,parsed.maps[i][j])) return false;
        if(parsed.maps[i][1]>codeBytes) return false;
        codeBytes-=parsed.maps[i][1];
    }
    parsed.keysAt=descriptor+8+parsed.count*32;
    result=parsed;
    return true;
}
} // namespace soundbytes
