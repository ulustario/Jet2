// Top-level .dat evento: 12 descrittori FileSection linkati da offset LE.
#pragma once
#include "Xbox360Disc.hpp"

namespace jet2::xbox360::eventdat {
namespace disc=jet2::xbox360::disc;
constexpr size_t parts_count=12;
constexpr size_t part_bytes=16;
struct Parts {
    size_t at[parts_count]{};
    size_t audioAt=0,audioBytes=0;
    uint32_t audioCount=0;
};

inline bool parse(const void* bytes,size_t length,Parts& result) {
    disc::View v(bytes,length);
    Parts p{};
    size_t at=16; // &FileSection::first
    for(size_t i=0;i<parts_count;++i) {
        if(at>length || length-at<part_bytes) return false;
        p.at[i]=at;
        if(i+1<parts_count) {
            uint32_t next{};
            if(!v.le32(at+4,next) || next<at+part_bytes || next>length-part_bytes) return false;
            at=next;
        }
    }
    p.audioAt=p.at[11]+part_bytes; // il banco segue il dodicesimo descrittore
    p.audioBytes=length-p.audioAt;
    if(p.audioBytes<16 || !v.le32(p.audioAt+4,p.audioCount)) return false;
    // Il parser WavInfo valida le singole entry; qui si identificano i confini.
    if(p.audioCount>(p.audioBytes-16)/16) return false;
    result=p;
    return true;
}
inline bool dialogue_present(const void* bytes,const Parts& p,bool& has,size_t* payloadBytes=nullptr) {
    // Il terzo descrittore, due record dopo, contiene size del dialogo.
    const size_t at=p.at[2]+2*part_bytes;
    const size_t end=p.at[3];
    if(at>end || end-at<part_bytes) return false;
    uint32_t size{};
    if(!disc::View(bytes,end).le32(at+8,size) || size>end-at-part_bytes) return false;
    has=size!=0;
    if(payloadBytes) *payloadBytes=size;
    return true;
}
} // namespace jet2::xbox360::eventdat
