#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace jet2::xbox360::texel {
// L'ordine memoria delle superfici guest è LE/BGRA; unsigned CPU sono nativi.
inline uint16_t load16(const void* ptr){
    const auto* p=static_cast<const uint8_t*>(ptr);
    return uint16_t(p[0])|uint16_t(p[1])<<8;
}
inline uint32_t load32(const void* ptr){
    const auto* p=static_cast<const uint8_t*>(ptr);
    return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;
}
inline void store16(void* ptr,uint16_t v){
    auto* p=static_cast<uint8_t*>(ptr);p[0]=uint8_t(v);p[1]=uint8_t(v>>8);
}
inline void store24(void* ptr,uint32_t v){
    auto* p=static_cast<uint8_t*>(ptr);p[0]=uint8_t(v);p[1]=uint8_t(v>>8);p[2]=uint8_t(v>>16);
}
inline void store32(void* ptr,uint32_t v){
    auto* p=static_cast<uint8_t*>(ptr);store24(p,v);p[3]=uint8_t(v>>24);
}
inline void copy32(void* dst,const void* src){memcpy(dst,src,4);}
// Tabella colori non compressi documentata in XDK/D3D/pixeljar.hpp.
// Non usare il pitch per inferire il bpp di una riga padded.
inline unsigned pixel_bytes(uint32_t f){
    switch(f){
    case 0x00:case 0x01:case 0x0B:case 0x13:case 0x19:case 0x1B:case 0x1F:return 1;
    case 0x02:case 0x03:case 0x04:case 0x05:case 0x10:case 0x11:case 0x16:case 0x17:
    case 0x1A:case 0x1C:case 0x1D:case 0x20:case 0x27:case 0x28:case 0x29:case 0x2C:
    case 0x2D:case 0x30:case 0x31:case 0x32:case 0x35:case 0x37:case 0x38:case 0x39:
    case 0x3D:case 0x3E:return 2;
    case 0x06:case 0x07:case 0x12:case 0x1E:case 0x2A:case 0x2B:case 0x2E:case 0x2F:
    case 0x33:case 0x3A:case 0x3B:case 0x3C:case 0x3F:case 0x40:case 0x41:return 4;
    default:return 0;
    }
}
// pitch può essere negativo con puntatore alla prima riga logica.
// Non scrivere padding. Il chiamante (Lock) possiede l'intera estensione.
inline bool fill_le(void* dst,unsigned w,unsigned h,int pitch,unsigned bpp,uint32_t value){
    if(!dst||!w||!h||(bpp!=1&&bpp!=2&&bpp!=4)||pitch==INT32_MIN)return false;
    const size_t stride=pitch<0?size_t(-pitch):size_t(pitch);
    if(w>SIZE_MAX/bpp||stride<size_t(w)*bpp||h-1>size_t(PTRDIFF_MAX)/stride)return false;
    auto* row=static_cast<uint8_t*>(dst);
    for(unsigned y=0;y<h;++y){
        for(unsigned x=0;x<w;++x){
            auto* p=row+size_t(x)*bpp;
            if(bpp==4)store32(p,value);
            else if(bpp==2)store16(p,uint16_t(value));
            else *p=uint8_t(value);
        }
        if(y+1<h)row+=pitch;
    }
    return true;
}
}
