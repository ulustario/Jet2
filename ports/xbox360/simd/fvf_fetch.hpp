#pragma once
#include <stddef.h>
#include <stdint.h>
#include "fvf_host.inc"

// Bridge CPU: riusa layout/fetch del desktop, non introduce nuove semantiche
// ATTR e non scambia le parole native normalizzate dal loader.
namespace jet2::xbox360::fvf {
struct FetchInfo {
    uint16_t attributes=0;
    uint32_t stride_bytes=0;
    uint32_t vertex_count=0;
};
// Solo FVF fixed function DOPO skinning CPU (XYZ o XYZRHW). Gli input
// programmabili o gli indici osso ancora packed non vanno scambiati per float.
inline bool expand_fixed_fvf(uint32_t flags,const void* source,size_t source_bytes,
                             size_t count,size_t source_stride,float* output,
                             size_t output_floats,FetchInfo& result) {
    result={};
    constexpr uint32_t allowed=0x00ff0000|0x00000f00|0x000000de;
    unsigned position=flags&0xe,tex_count=(flags>>8)&15;
    if((flags&~allowed)||(position!=2&&position!=4)||tex_count>4||
       !source||!output||!count||source_stride>UINT32_MAX||count>UINT32_MAX||
       (source_stride&3)||(reinterpret_cast<uintptr_t>(source)&3)||
       (reinterpret_cast<uintptr_t>(output)&3))return false;
    desktop::VertexLayout layout;
    desktop::LayoutFromFvf(flags,layout);
    unsigned packed=0,width=0;
    for(unsigned i=0;i<16;++i)if(layout.attributes&(1u<<i)){
        unsigned bytes=desktop::TypeSize(layout.slot[i].type);
        if(!bytes)return false;
        packed=std::max(packed,unsigned(layout.slot[i].offset)+bytes);
        width+=4;
    }
    if(!packed||!width||packed>source_stride||
       count-1>(SIZE_MAX-packed)/source_stride||
       count>SIZE_MAX/width||count*width>output_floats||
       count*width>SIZE_MAX/sizeof(float))return false;
    const size_t span=(count-1)*source_stride+packed,output_bytes=count*width*sizeof(float);
    const auto src_addr=reinterpret_cast<uintptr_t>(source),dst_addr=reinterpret_cast<uintptr_t>(output);
    if(span>source_bytes||span>UINTPTR_MAX-src_addr||output_bytes>UINTPTR_MAX-dst_addr||
       (src_addr<dst_addr+output_bytes&&dst_addr<src_addr+span))return false;
    unsigned at=0;
    for(unsigned i=0;i<16;++i)if(layout.attributes&(1u<<i)){
        const auto& slot=layout.slot[i];
        desktop::FetchAttribute(static_cast<const uint8_t*>(source)+slot.offset,
                                static_cast<uint32_t>(source_stride),slot.type,output+at,width,static_cast<uint32_t>(count));
        at+=4;
    }
    result={layout.attributes,width*uint32_t(sizeof(float)),static_cast<uint32_t>(count)};
    return true;
}
}
