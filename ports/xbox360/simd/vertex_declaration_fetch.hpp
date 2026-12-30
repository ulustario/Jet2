#pragma once
#include "fvf_fetch.hpp"

// Bridge programmabile CPU. I token e le costanti sono DWORD native;
// ogni WORD/DWORD/float del vertex stream è già normalizzato. Le componenti
// UBYTE sono byte in ordine logico, non DWORD endian-swapped.
namespace jet2::xbox360::fvf {
using Declaration=desktop::VertexShaderObject;
inline bool valid_type(uint8_t type){
    unsigned n=type>>4,k=type&15;
    if(type==0x02||type==0x72||type==0x40||type==0x36)return true;
    return n>=1&&n<=4&&(k==1||k==2||k==4||k==5);
}
// Preflight prima del ParseDeclaration originale, che usa un terminatore
// senza limite. Non si introduce un mapping nuovo per le semantiche.
inline bool parse_vertex_declaration(const uint32_t* tokens,size_t words,Declaration& result){
    result={};
    if(!tokens||!words||words>4096||(reinterpret_cast<uintptr_t>(tokens)&3))return false;
    size_t cursor=0;uint32_t offset=0;
    bool ended=false;
    for(;cursor<words;){
        uint32_t t=tokens[cursor++];
        if(t==0xffffffff){ended=cursor==words;break;}
        switch(t>>29){
        case 0: // NOP
            if(t!=0)return false;
            break;
        case 1:
            if(t&0x0ffffff0)return false;
            offset=0;break;
        case 2:
            if(t&0x10000000){
                if(t&0x07f0ffff)return false;
                uint32_t n=(t>>16)&15;
                offset+=(t&0x08000000)?n:4*n;
            }else{
                uint8_t type=uint8_t(t>>16);unsigned reg=t&31;
                if((t&0x0f00ffe0)||reg>=16||!valid_type(type))return false;
                offset+=desktop::TypeSize(type);
            }
            if(offset>0xffff)return false;
            break;
        case 4:{
            if(t&0x01ffff00)return false;
            unsigned n=(t>>25)&15,address=t&255;
            if(!n||address+n>192||4*n>words-cursor)return false;
            cursor+=4*n;break;
        }
        // Tessellator/altre dichiarazioni non gestite da Jet2 host.
        default:return false;
        }
    }
    if(!ended)return false;
    desktop::ParseDeclaration(tokens,result);
    return true;
}
struct StreamView { const uint8_t* bytes=nullptr; size_t length=0; uint32_t stride=0; };
inline bool expand_vertex_declaration(const Declaration& declaration,const StreamView streams[16],
        size_t first,size_t count,float* output,size_t output_floats,FetchInfo& result){
    result={};
    if(!streams||!count||first>UINT32_MAX||count>UINT32_MAX||!output||
       (reinterpret_cast<uintptr_t>(output)&3)||count-1>SIZE_MAX-first)return false;
    const auto& layout=declaration.layout;
    uint16_t mask=0;unsigned width=0;
    // Come host.Fetch, stream non associati significa input default shader.
    for(unsigned i=0;i<16;++i)if(layout.attributes&(1u<<i)){
        const auto& slot=layout.slot[i];
        if(slot.stream>=16||!valid_type(slot.type)||slot.type==0x02)return false;
        const auto& v=streams[slot.stream];
        if(!v.bytes){if(v.length||v.stride)return false;continue;}
        unsigned size=desktop::TypeSize(slot.type);
        size_t end=unsigned(slot.offset)+size;
        if(!size||!v.stride||end>v.stride||first+count-1>(SIZE_MAX-end)/v.stride)return false;
        size_t span=(first+count-1)*v.stride+end;
        if(span>v.length||span>UINTPTR_MAX-reinterpret_cast<uintptr_t>(v.bytes))return false;
        mask|=1u<<i;width+=4;
    }
    // Default-only (nessun vertex buffer) richiede percorso draw distinto.
    if(!width||count>SIZE_MAX/width||count*width>output_floats||
       count*width>SIZE_MAX/sizeof(float))return false;
    size_t size=count*width*sizeof(float);
    const auto dst=reinterpret_cast<uintptr_t>(output);
    if(size>UINTPTR_MAX-dst)return false;
    for(unsigned i=0;i<16;++i)if(mask&(1u<<i)){
        const auto& slot=layout.slot[i];const auto& v=streams[slot.stream];
        const auto src=reinterpret_cast<uintptr_t>(v.bytes);
        // Verifica solo l'intervallo realmente letto da questo attributo.
        size_t begin=first*v.stride+slot.offset,end=(first+count-1)*v.stride+slot.offset+desktop::TypeSize(slot.type);
        if(src+begin<dst+size&&dst<src+end)return false;
    }
    unsigned at=0;
    for(unsigned i=0;i<16;++i)if(mask&(1u<<i)){
        const auto& slot=layout.slot[i];const auto& v=streams[slot.stream];
        desktop::FetchAttribute(v.bytes+first*v.stride+slot.offset,v.stride,slot.type,output+at,width,static_cast<uint32_t>(count));
        at+=4;
    }
    result={mask,width*uint32_t(sizeof(float)),static_cast<uint32_t>(count)};
    return true;
}
}
