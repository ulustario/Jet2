// Ridimensionamento del solo scanout fisico: nessuna nuova risoluzione di
// rendering. Il frame originale 640x480 resta 4:3 sul display 720p.
#pragma once
#include <cstdint>
namespace jet2::xbox360::graphics {
struct FitExtent {std::uint32_t width=0,height=0;};
constexpr bool fit_display_extent(std::uint32_t w,std::uint32_t h,
                                  std::uint32_t out_w,std::uint32_t out_h,FitExtent& result) {
    result={};
    if(!w||!h||!out_w||!out_h||w>1920||h>1080||out_w>1920||out_h>1080)return false;
    // Confronto rapporti esatto e arrotondamento al pixel più vicino.
    if(std::uint64_t(w)*out_h>=std::uint64_t(h)*out_w) {
        result.width=out_w;
        result.height=std::uint32_t((std::uint64_t(h)*out_w+w/2)/w);
        if(!result.height)result.height=1;
    } else {
        result.height=out_h;
        result.width=std::uint32_t((std::uint64_t(w)*out_h+h/2)/h);
        if(!result.width)result.width=1;
    }
    return result.width<=out_w&&result.height<=out_h;
}
}
