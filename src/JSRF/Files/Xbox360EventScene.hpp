// Normalizza solo i campi numerici letti dai parser originali Scene/Dialogue.
// I nomi, i testi, e gli header opachi copiati dal loader non vengono swappati.
#pragma once
#include "Xbox360Disc.hpp"
#include <vector>
#include <cstring>

namespace jet2::xbox360::eventdat {
namespace disc=jet2::xbox360::disc;
class NativeCopy {
    disc::View source_;
    std::vector<uint8_t>& dest_;
    size_t pos_=0;
public:
    NativeCopy(const void* bytes,size_t length,std::vector<uint8_t>& dest):source_(bytes,length),dest_(dest) {
        const auto* p=static_cast<const uint8_t*>(bytes);
        dest_.assign(p,p+length);
    }
    size_t pos()const { return pos_; }
    size_t left()const { return dest_.size()-pos_; }
    bool raw(size_t count) {
        if(count>left()) return false;
        pos_+=count;return true;
    }
    bool word(uint32_t& v) {
        if(!source_.le32(pos_,v)) return false;
        std::memcpy(dest_.data()+pos_,&v,4);
        pos_+=4;return true;
    }
    bool words(size_t count) {
        if(count>left()/4) return false;
        for(size_t i=0;i<count;++i) {uint32_t v{};if(!word(v)) return false;}
        return true;
    }
    bool table(size_t stride) {
        uint32_t count{};
        if(!word(count) || count>left()/4/stride) return false;
        return words(size_t(count)*stride);
    }
    bool string(bool aligned) {
        // Il parser originale copia in char name[260].
        const size_t max=left()<260?left():260;
        const auto* end=static_cast<const uint8_t*>(std::memchr(dest_.data()+pos_,0,max));
        if(!end) return false;
        if(!raw(size_t(end-(dest_.data()+pos_))+1)) return false;
        if(aligned) return raw((4-(pos_&3))&3);
        return true;
    }
    bool page() {
        // Marcatori '$r' delimitano le pagine, il contenuto resta byte.
        while(left()>=2) {
            if(dest_[pos_]=='$' && dest_[pos_+1]=='r') return raw(2);
            ++pos_;
        }
        return false;
    }
};

inline bool scene_native(const void* bytes,size_t length,std::vector<uint8_t>& result) {
    if(!bytes || length<48) return false;
    std::vector<uint8_t> copy;
    NativeCopy c(bytes,length,copy);
    uint32_t actors{};
    if(!c.raw(48) || !c.words(4) || !c.word(actors) ||
       actors>c.left()/(17*4)) return false;
    // 12 liste per attore (path, span, motion, scene, follow, turn, angle,
    // fov, cues audio, look, effects, voice). Stride dai campi del loader.
    constexpr size_t stride[]={3,3,8,13,6,3,3,3,10,3,11,5};
    for(size_t i=0;i<actors;++i) {
        if(!c.words(5)) return false;
        for(auto n:stride) if(!c.table(n)) return false;
    }
    if(!c.table(4) || !c.table(2)) return false; // fades, soundList
    uint32_t paths{};size_t eased=0;
    if(!c.word(paths) || paths>c.left()/12) return false;
    for(size_t i=0;i<paths;++i) {
        uint32_t easing{},tilt{},points{};
        if(!c.word(easing) || !c.word(tilt) || !c.word(points) || points>c.left()/16) return false;
        if(!c.words(size_t(points)*4)) return false;
        if(easing) ++eased;
    }
    if(eased>c.left()/1200 || !c.words(eased*300) || !c.table(1)) return false;
    uint32_t motions{},extra{};
    if(!c.word(motions) || !c.word(extra) || motions>c.left()/40 ||
       extra>UINT32_MAX-motions) return false;
    for(size_t i=0;i<motions;++i) {
        // Sei parole motionHeader sono solo copiate e liberate in Jet2:
        // non supponiamo un loro formato finche non saranno interpretate.
        if(!c.words(3) || !c.raw(24) || !c.string(true)) return false;
    }
    uint32_t kinds{};
    if(!c.word(kinds) || kinds>c.left()/44) return false;
    for(size_t i=0;i<kinds;++i) if(!c.words(10) || !c.string(true)) return false;
    uint32_t animations{};
    if(!c.word(animations) || animations>c.left()) return false;
    for(size_t i=0;i<animations;++i) if(!c.string(false)) return false;
    result.swap(copy);
    return true;
}

inline bool dialogue_native(const void* bytes,size_t length,std::vector<uint8_t>& result) {
    if(!bytes || length<36) return false;
    std::vector<uint8_t> copy;
    NativeCopy c(bytes,length,copy);
    uint32_t lines[5]{};
    size_t total=0,pages=0;
    if(!c.words(4)) return false;
    for(auto& count:lines) {
        if(!c.word(count) || count>c.left()/4 || size_t(count)>SIZE_MAX-total) return false;
        total+=count;
    }
    if(total>c.left()/20) return false; // pageCounts + quattro tabelle
    for(size_t i=0;i<total;++i) {
        uint32_t n{};
        if(!c.word(n) || !n || size_t(n)>SIZE_MAX-pages) return false;
        pages+=n;
    }
    if(!c.words(total*4) || !c.words(pages)) return false; // quattro tabelle e pageFrames
    if(pages>c.left()/2) return false;
    for(size_t i=0;i<pages;++i) if(!c.page()) return false;
    // Il parser copia size=end-text+1 e poi sovrascrive l'ultimo byte
    // con NUL; la sentinella rende sicura anche l'ultima pagina al limite.
    copy.push_back(0);
    result.swap(copy);
    return true;
}
} // namespace jet2::xbox360::eventdat
