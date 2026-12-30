// Lettura metadati banchi SE: FileSection e RIFF, senza alterare i byte.
#pragma once
#include "../Files/Xbox360Disc.hpp"

namespace jet2::xbox360::bank {
namespace disc=jet2::xbox360::disc;
constexpr size_t first_entry=16, entry_bytes=16;
constexpr uint32_t RIFF=0x46464952,WAVE=0x45564157,FMT=0x20746d66,DATA=0x61746164,SMPL=0x6c706d73;
struct WaveEntry {
    size_t fileAt=0;
    uint32_t bytes=0;
    uint16_t tag=0,channels=0,bits=0;
    uint32_t rate=0,loopStart=0,loopEnd=0;
    bool loop=false;
};

inline bool riff(const void* bytes,size_t length,WaveEntry& out) {
    disc::View v(bytes,length);
    uint32_t id{},body{},kind{};
    if(!v.le32(0,id) || id!=RIFF || !v.le32(4,body) ||
       !v.le32(8,kind) || kind!=WAVE || body<4 || body>length-8) return false;
    const size_t limit=size_t(body)+8;
    WaveEntry parsed{};
    bool fmt=false,data=false,loop=false;
    for(size_t at=12;at<limit;) {
        uint32_t code{},size{};
        if(limit-at<8 || !v.le32(at,code) || !v.le32(at+4,size)) return false;
        const size_t content=at+8;
        if(size>limit-content) return false;
        const size_t end=content+size;
        if(code==FMT && !fmt) {
            if(size<16 || !v.le16(content,parsed.tag) || !v.le16(content+2,parsed.channels) ||
               !v.le32(content+4,parsed.rate) || !v.le16(content+14,parsed.bits) ||
               !parsed.channels || !parsed.rate) return false;
            fmt=true;
        } else if(code==DATA) {
            data=true;
        } else if(code==SMPL && !loop) {
            uint32_t loops{};
            if(size>=36 && v.le32(content+28,loops) && loops) {
                if(size<60 || !v.le32(content+44,parsed.loopStart) ||
                   !v.le32(content+48,parsed.loopEnd)) return false;
                loop=true;
            }
        }
        // Un chunk RIFF di lunghezza dispari possiede un byte di padding.
        if((size&1) && end==limit) return false;
        at=end+(size&1);
    }
    if(!fmt || !data) return false;
    parsed.loop=loop && parsed.tag==1;
    if(parsed.loop && parsed.loopStart>parsed.loopEnd) return false;
    out=parsed;
    return true;
}

inline bool parse(const void* bytes,size_t length,WaveEntry* entries,size_t capacity,uint32_t& count) {
    disc::View v(bytes,length);
    uint32_t n{};
    if(!v.le32(4,n) || !n || n>capacity || !entries ||
       length<first_entry || n>(length-first_entry)/entry_bytes) return false;
    size_t at=first_entry;
    for(size_t i=0;i<n;++i) {
        uint32_t next{},size{};
        if(at>length || length-at<entry_bytes || !v.le32(at+4,next) || !v.le32(at+8,size)) return false;
        const size_t dataAt=at+entry_bytes;
        if(size>length-dataAt) return false;
        WaveEntry e{};
        const auto* data=static_cast<const uint8_t*>(bytes)+dataAt;
        if(!riff(data,size,e)) return false;
        e.fileAt=dataAt; e.bytes=size; entries[i]=e;
        // Segui il prossimo offset assoluto nella sezione, come WavInfo originale.
        // L'ultima entry non richiede un next valido.
        if(i+1<n) {
            if(next<dataAt+size || next>length-entry_bytes) return false;
            at=next;
        }
    }
    count=n;
    return true;
}
inline size_t remaining(const void* base,size_t received,const void* pointer) {
    if(!base || !pointer) return 0;
    const auto b=reinterpret_cast<uintptr_t>(base),p=reinterpret_cast<uintptr_t>(pointer);
    if(p<b || p-b>=received) return 0;
    return received-(p-b);
}
} // namespace jet2::xbox360::bank
