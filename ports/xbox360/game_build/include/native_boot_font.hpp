#pragma once
// Formato pubblicamente ricostruito dal caricatore MUSASHI: 96 metriche LE + atlas 2bpp.
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace jet2::xbox360 {
inline constexpr std::size_t boot_font_glyph_count=96;
inline constexpr std::size_t boot_font_metric_bytes=0x600;
inline constexpr std::size_t boot_font_bitmap_bytes=0x1000;
inline constexpr std::size_t boot_font_file_bytes=boot_font_metric_bytes+boot_font_bitmap_bytes;

inline std::uint32_t font_le32(const std::uint8_t* p) noexcept {
    return std::uint32_t(p[0]) | std::uint32_t(p[1])<<8 |
           std::uint32_t(p[2])<<16 | std::uint32_t(p[3])<<24;
}

inline bool font_float(const std::uint8_t* p,float& v) noexcept {
    static_assert(sizeof(float)==4,"font IEEE float32");
    const auto bits=font_le32(p);
    if ((bits & 0x7f800000)==0x7f800000) return false;
    std::memcpy(&v,&bits,sizeof v);
    return true;
}

template<class Glyph>
bool decode_boot_font_metrics(Glyph* output,const std::uint8_t* data,
                              std::size_t size) noexcept {
    static_assert(sizeof(Glyph)==16,"layout metriche font originale");
    if (!output || !data || size<boot_font_file_bytes) return false;
    Glyph glyphs[boot_font_glyph_count]{};
    for(std::size_t i=0;i<boot_font_glyph_count;++i) {
        const auto* p=data+i*16;
        auto& g=glyphs[i];
        if (!font_float(p,g.u) || !font_float(p+4,g.v) || !font_float(p+8,g.width)) return false;
        // I campi sono coordinate normalizzate e larghezze in pixel.
        if (g.u<0 || g.u>1 || g.v<0 || g.v>1 || g.width<0 || g.width>128) return false;
        g.unused_0x0C=font_le32(p+12);
    }
    std::memcpy(output,glyphs,sizeof glyphs);
    return true;
}
}
