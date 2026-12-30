#pragma once
#include "Xbox360Effect.hpp"
#include "Xbox360PlayerBin.hpp"
namespace jet2::xbox360::disc {
// Event BIN: 9 top-level headers, payload physically following each header.
// Validate all boundaries before allocating or relocating any data.
inline bool event_bin_sections(const void* bytes,std::size_t size,MapSpan (&out)[9]){
    if(size>64*1024*1024)return false;
    MapSpan spans[9]{};std::size_t at=16,next=0;
    for(unsigned i=0;i<9;++i){
        if(!effect_outer(bytes,size,at,i==8,spans[i],next))return false;
        at=next;
    }
    for(unsigned i=0;i<9;++i)out[i]=spans[i];
    return true;
}
inline bool event_cloth_data(MapSpan section,std::size_t count,std::vector<std::uint8_t>& out){
    constexpr std::size_t prefix=32,clothOffset=0x1648,stride=0x250;
    View v(section.data,section.size);
    if(!count&&!v.fits(0,prefix+clothOffset)){out.clear();return true;}
    if(!v.array(prefix+clothOffset,count,stride))return false;
    const auto size=clothOffset+count*stride;
    std::vector<std::uint8_t> data(section.data+prefix,section.data+prefix+size);
    View raw(section.data+prefix,size);
    for(std::size_t i=0;i<count;++i)native_words(raw,data.data(),clothOffset+i*stride,0x44/4);
    out=std::move(data);return true;
}
} // namespace jet2::xbox360::disc
