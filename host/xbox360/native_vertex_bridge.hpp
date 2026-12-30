#pragma once
#include "../../ports/xbox360/simd/vertex_declaration_fetch.hpp"

// Glue CPU per il contratto D3DDevice_* (pointer-only legacy). Il chiamante
// fornisce il controllo reale della memoria nativa: nessuna finta capacità.
namespace jet2::xbox360::vertex_bridge {
template<class Readable>
bool declaration_words(const uint32_t* tokens,Readable readable,size_t& words){
    words=0;
    if(!tokens||(reinterpret_cast<uintptr_t>(tokens)&3))return false;
    const auto addr=reinterpret_cast<uintptr_t>(tokens);
    constexpr size_t limit=4096;
    if(addr>UINTPTR_MAX-limit*sizeof(uint32_t))return false;
    size_t cursor=0;
    while(cursor<limit){
        auto* p=reinterpret_cast<const uint32_t*>(addr+cursor*sizeof(uint32_t));
        if(!readable(p,sizeof(uint32_t)))return false;
        uint32_t t;std::memcpy(&t,p,sizeof(t));++cursor;
        if(t==0xffffffff){words=cursor;return true;}
        if((t>>29)==4){
            size_t payload=4*((t>>25)&15);
            if(payload>limit-cursor)return false;
            const auto* data=reinterpret_cast<const void*>(addr+cursor*sizeof(uint32_t));
            if(payload&&!readable(data,payload*sizeof(uint32_t)))return false;
            cursor+=payload;
        }
    }
    return false;
}
struct RawStream {
    const uint8_t* bytes=nullptr;
    size_t capacity=0;
    uint32_t stride=0;
    bool capacity_known=false;
};
struct PreparedStreams {
    fvf::StreamView streams[16]{};
    uint16_t mask=0;
    size_t floats=0;
};
// Converte le informazioni della risorsa (size reale per buffer creati,
// unknown per DrawUP/registered) in span limitati da memoria/stride.
template<class Readable>
bool prepare_streams(const fvf::desktop::VertexLayout& layout,const RawStream raw[16],
                     size_t first,size_t count,Readable readable,PreparedStreams& result){
    result={};
    if(!raw||!count||first>UINT32_MAX||count>UINT32_MAX||count-1>SIZE_MAX-first)return false;
    size_t ends[16]{};
    unsigned width=0;
    for(unsigned reg=0;reg<16;++reg)if(layout.attributes&(1u<<reg)){
        const auto& slot=layout.slot[reg];
        if(slot.stream>=16||!fvf::valid_type(slot.type)||slot.type==0x02)return false;
        const auto& stream=raw[slot.stream];
        if(!stream.bytes){if(stream.capacity||stream.stride)return false;continue;}
        size_t end=unsigned(slot.offset)+fvf::desktop::TypeSize(slot.type);
        if(!end||!stream.stride||end>stream.stride)return false;
        if(end>ends[slot.stream])ends[slot.stream]=end;
        result.mask|=1u<<reg;width+=4;
    }
    if(width&&(count>SIZE_MAX/width||count*width>SIZE_MAX/sizeof(float)))return false;
    result.floats=count*width;
    for(unsigned i=0;i<16;++i)if(ends[i]){
        const auto& stream=raw[i];
        if(first+count-1>(SIZE_MAX-ends[i])/stream.stride)return false;
        size_t required=(first+count-1)*stream.stride+ends[i];
        if(required>UINTPTR_MAX-reinterpret_cast<uintptr_t>(stream.bytes)||
           (stream.capacity_known&&required>stream.capacity)||
           !readable(stream.bytes,required))return false;
        // Incluso per DrawUP, il fetch non può leggere oltre required;
        // IsBadReadPtr etc. devono aver verificato il range prima.
        result.streams[i]={stream.bytes,required,stream.stride};
    }
    return true;
}
}
