// Byte layout of guest Xbox textures. Input is LE; output GPU BGRA bytes.
// Numeric ARGB used by CPU/UI is deliberately distinct from BGRA storage.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>
namespace texture_bytes {
constexpr std::uint16_t le16(const std::uint8_t* p) {
    return std::uint16_t(p[0])|std::uint16_t(p[1])<<8;
}
constexpr std::uint32_t le32(const std::uint8_t* p) {
    return std::uint32_t(p[0])|std::uint32_t(p[1])<<8|std::uint32_t(p[2])<<16|std::uint32_t(p[3])<<24;
}
constexpr std::uint64_t le64(const std::uint8_t* p) {
    return std::uint64_t(le32(p))|(std::uint64_t(le32(p+4))<<32);
}
constexpr std::uint32_t argb(unsigned a,unsigned r,unsigned g,unsigned b) {return a<<24|r<<16|g<<8|b;}
constexpr void store_bgra(std::uint8_t* p,std::uint32_t v) {
    p[0]=std::uint8_t(v);p[1]=std::uint8_t(v>>8);p[2]=std::uint8_t(v>>16);p[3]=std::uint8_t(v>>24);
}
constexpr unsigned e4(unsigned v){return v*17;}
constexpr unsigned e5(unsigned v){return v<<3|v>>2;}
constexpr unsigned e6(unsigned v){return v<<2|v>>4;}
constexpr int clamp(int v){return v<0?0:v>255?255:v;}
constexpr unsigned pixel_bytes(unsigned f) {
    switch(f) {
    case 0x00:case 0x13:case 0x01:case 0x1B:case 0x19:case 0x1F:return 1;
    case 0x02:case 0x10:case 0x03:case 0x1C:case 0x04:case 0x1D:case 0x05:case 0x11:
    case 0x1A:case 0x20:case 0x28:case 0x17:case 0x29:case 0x16:case 0x24:case 0x25:return 2;
    case 0x06:case 0x12:case 0x07:case 0x1E:case 0x3A:case 0x3F:case 0x3B:case 0x40:
    case 0x3C:case 0x41:return 4;
    default:return 0; // mantenuto colore magenta diagnostico
    }
}
constexpr std::uint32_t pixel(unsigned f,const std::uint8_t* p) {
    const unsigned size=pixel_bytes(f);
    const std::uint32_t v=size==4?le32(p):size==2?le16(p):size==1?p[0]:0;
    switch(f) {
    case 0x00:case 0x13:return argb(255,v,v,v);
    case 0x01:case 0x1B:return v*0x01010101;
    case 0x19:case 0x1F:return argb(v,255,255,255);
    case 0x02:case 0x10:return argb(v&0x8000?255:0,e5(v>>10&31),e5(v>>5&31),e5(v&31));
    case 0x03:case 0x1C:return argb(255,e5(v>>10&31),e5(v>>5&31),e5(v&31));
    case 0x04:case 0x1D:return argb(e4(v>>12),e4(v>>8&15),e4(v>>4&15),e4(v&15));
    case 0x05:case 0x11:return argb(255,e5(v>>11),e6(v>>5&63),e5(v&31));
    case 0x06:case 0x12:return v;
    case 0x07:case 0x1E:return v|0xff000000;
    case 0x1A:case 0x20:return argb(v>>8,v&255,v&255,v&255);
    case 0x28:case 0x17:return argb(v>>8,v&255,v>>8,v&255);
    case 0x29:case 0x16:return argb(v&255,v>>8,v>>8,v&255);
    case 0x3A:case 0x3F:return (v&0xff00ff00)|(v>>16&255)|(v&255)<<16;
    case 0x3B:case 0x40:return argb(v&255,v>>8&255,v>>16&255,v>>24);
    case 0x3C:case 0x41:return argb(v&255,v>>24,v>>16&255,v>>8&255);
    default:return 0xffff00ff;
    }
}
template<unsigned F>
constexpr void convert_pixels(const std::uint8_t* src,std::uint8_t* dst,std::size_t width) {
    constexpr unsigned size=pixel_bytes(F);
    for(std::size_t x=0;x<width;++x)store_bgra(dst+x*4,pixel(F,size?src+x*size:nullptr));
}
constexpr bool convert(unsigned f,const std::uint8_t* src,std::size_t src_bytes,std::uint8_t* dst,std::size_t dst_bytes,std::size_t width) {
    const unsigned size=pixel_bytes(f);
    if(!dst||width>dst_bytes/4||(size&&(!src||width>src_bytes/size)))return false;
    if(f==0x24||f==0x25) {
        if(width&1)return false; // YUV422: una coppia per quattro byte
        for(std::size_t x=0;x<width;x+=2) {
            const auto* p=src+x*2;
            const int y0=f==0x24?p[0]:p[1],y1=f==0x24?p[2]:p[3];
            const int u=(f==0x24?p[1]:p[0])-128,v=(f==0x24?p[3]:p[2])-128;
            for(unsigned k=0;k<2;++k) {
                const int c=(k?y1:y0)-16;
                store_bgra(dst+(x+k)*4,argb(255,clamp((298*c+409*v+128)>>8),
                    clamp((298*c-100*u-208*v+128)>>8),clamp((298*c+516*u+128)>>8)));
            }
        }
    } else {
        // Dispatch una volta per riga: il compilatore specializza ogni
        // ciclo, nessuno switch per texel nella release PC/PowerPC.
        switch(f) {
        case 0x00:case 0x13:convert_pixels<0x00>(src,dst,width);break;
        case 0x01:case 0x1B:convert_pixels<0x01>(src,dst,width);break;
        case 0x19:case 0x1F:convert_pixels<0x19>(src,dst,width);break;
        case 0x02:case 0x10:convert_pixels<0x02>(src,dst,width);break;
        case 0x03:case 0x1C:convert_pixels<0x03>(src,dst,width);break;
        case 0x04:case 0x1D:convert_pixels<0x04>(src,dst,width);break;
        case 0x05:case 0x11:convert_pixels<0x05>(src,dst,width);break;
        case 0x06:case 0x12:convert_pixels<0x06>(src,dst,width);break;
        case 0x07:case 0x1E:convert_pixels<0x07>(src,dst,width);break;
        case 0x1A:case 0x20:convert_pixels<0x1A>(src,dst,width);break;
        case 0x28:case 0x17:convert_pixels<0x28>(src,dst,width);break;
        case 0x29:case 0x16:convert_pixels<0x29>(src,dst,width);break;
        case 0x3A:case 0x3F:convert_pixels<0x3A>(src,dst,width);break;
        case 0x3B:case 0x40:convert_pixels<0x3B>(src,dst,width);break;
        case 0x3C:case 0x41:convert_pixels<0x3C>(src,dst,width);break;
        default:convert_pixels<0xff>(nullptr,dst,width);break;
        }
    }
    return true;
}
inline bool convert_row(unsigned f,const std::uint8_t* src,std::size_t src_bytes,std::uint8_t* dst,std::size_t dst_bytes,std::size_t width) {
    // Conserva il percorso memcpy originale per BGRA nativo del file.
    if(f==0x06||f==0x12) {
        if(!src||!dst||width>src_bytes/4||width>dst_bytes/4)return false;
        std::memcpy(dst,src,width*4);return true;
    }
    return convert(f,src,src_bytes,dst,dst_bytes,width);
}
constexpr bool solid(unsigned format,const std::uint8_t* bytes,std::size_t size) {
    if(!bytes||format==0x0F)return false;
    if(format==0x0C) {
        if(size%8)return false;
        for(std::size_t i=0;i<size;i+=8) {
            const auto block=le64(bytes+i);
            if((block&0xffff)<=(block>>16&0xffff)&&(block>>32&block>>33&0x55555555))return false;
        }
    } else if(format==0x0E) {
        if(size%16)return false;
        for(std::size_t i=0;i<size;i+=16)if(~le64(bytes+i))return false;
    } else {
        if(size%4)return false;
        for(std::size_t i=3;i<size;i+=4)if(bytes[i]!=255)return false;
    }
    return true;
}
constexpr std::uint64_t hash(const std::uint8_t* p,std::size_t bytes,std::uint64_t seed) {
    auto a=seed^0x9E3779B97F4A7C15ull,b=seed+0x632BE59BD9B4E019ull;
    const auto words=bytes/8;
    std::size_t i=0;
    for(;i+2<=words;i+=2) {
        a=(a^le64(p+i*8))*0x100000001B3ull;
        b=(b^le64(p+(i+1)*8))*0xC2B2AE3D27D4EB4Full;
    }
    for(std::size_t n=i*8;n<bytes;++n)a=(a^p[n])*0x100000001B3ull;
    return a^(b>>29)^(b<<35);
}
// Asset PNG/skin CPU: vector<uint32_t> contiene valori ARGB, non
// necessariamente byte BGRA. Mantiene l'upload senza copia su LE.
inline const void* native_argb_to_bgra(const std::vector<std::uint32_t>& pixels,std::vector<std::uint8_t>& staging) {
    const std::uint32_t order=1;
    if(*reinterpret_cast<const std::uint8_t*>(&order)==1)return pixels.data();
    staging.resize(pixels.size()*4);
    for(std::size_t i=0;i<pixels.size();++i)store_bgra(staging.data()+i*4,pixels[i]);
    return staging.data();
}
}
