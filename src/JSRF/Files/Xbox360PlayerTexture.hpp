#pragma once
#include "Xbox360Disc.hpp"

namespace jet2::xbox360::disc {
// Record disco TextureRecordDisc (+0x20 pixel). MGameGL usa dimensione
// quadrata per il 2D; depth esplicita solo con flag volume.
// Il backend riceve ancora byte Xbox originali (BC blocks/raw pixel).
struct PlayerTexturePlan {
    std::uint32_t key=0,flags=0,levels=0;
    std::uint16_t width=0,depth=0;
    const std::uint8_t* pixels=nullptr;
    std::size_t pixelBytes=0;
};
inline bool player_texture_plan(const void* data,std::size_t size,PlayerTexturePlan& out) {
    View v(data,size);
    TextureHeader h{};
    if (!texture_header(v,h) || !h.key || h.key==0x100 || h.key==0x101 ||
        !h.width || h.width>4096 || (h.width&(h.width-1))) return false;
    auto format=h.flags&15, kind=h.flags&0x0F000000;
    if ((format<1 || format>6) && format!=15) return false;
    if ((kind && kind!=0x01000000) || (h.flags&0x1800)) return false; // no file handle/render target/depth
    auto volume=(h.flags&0x8000)!=0;
    auto compressed=(h.flags&0x1C0300)!=0;
    std::uint32_t depth=volume?(h.height?h.height:1):1;
    if ((volume && (depth>512 || (depth&(depth-1)))) ||
        (!volume && h.height && h.height!=h.width)) return false;
    if (compressed && h.width<4) return false; // loader storico non legge mip BC inferiori a 4
    std::uint32_t levels=h.flags&0x400?h.levels:1;
    unsigned maxLevels=1;
    for (auto extent=std::uint32_t(h.width);extent>1;extent>>=1) ++maxLevels; // il loader storico non clampa width a 1
    if (!levels || levels>maxLevels) return false;
    // Come ParseTexture, non passare livelli inferiori a quattro per BC:
    // LevelSize originale arrotonda a zero quando width < 4.
    if (compressed) while (levels>1 && (h.width>>(levels-1))<4) --levels;
    std::uint64_t total=0;
    for (std::uint32_t i=0;i<levels;++i) {
        auto width=std::uint32_t(h.width)>>i, z=depth>>i;
        if (!width) width=1;
        if (!z) z=1;
        std::uint64_t bytes=std::uint64_t(width)*width;
        if (compressed) bytes=bytes/16*((format==4||format==6)?16:8);
        else bytes*=format==15?1:((format==5||format==6)?4:2);
        total+=bytes*z;
    }
    if (total>64*1024*1024 || !v.fits(0x20,static_cast<std::size_t>(total))) return false;
    out={h.key,(h.flags&~std::uint32_t(0x0F000000))|0x01000000,levels,h.width,
        static_cast<std::uint16_t>(volume?depth:0),
        static_cast<const std::uint8_t*>(data)+0x20,static_cast<std::size_t>(total)};
    return true;
}
} // namespace jet2::xbox360::disc
