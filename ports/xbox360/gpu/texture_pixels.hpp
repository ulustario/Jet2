// Fixture sintetiche native BGRA8/BC1/BC2/BC3, senza dati del gioco.
#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
namespace jet2::xbox360::graphics {
constexpr unsigned texture_count=4;
constexpr unsigned tex_side=8;
constexpr unsigned frame_side=64;
constexpr unsigned staging_stride=256;
constexpr unsigned staging_bytes=texture_count*staging_stride;
constexpr const char* texture_names[]={"BGRA8","BC1_RGBA","BC2","BC3"};
using Pixel=std::array<std::uint8_t,4>;
// BGRA: rosso, verde, blu e giallo, in ordine di quadrante.
constexpr Pixel texture_colour(unsigned format,unsigned quadrant) {
    constexpr Pixel colors[]={{0,0,255,255},{0,255,0,255},{255,0,0,255},{0,255,255,255}};
    constexpr std::uint8_t alpha[4][4]={{64,128,192,255},{255,255,255,0},{51,119,170,255},{50,100,150,200}};
    Pixel p=colors[quadrant];p[3]=alpha[format][quadrant];
    if(format==1&&quadrant==3) p={0,0,0,0}; // modo BC1 trasparente.
    return p;
}
constexpr auto texture_fixture() {
    std::array<std::uint8_t,staging_bytes> data{};
    for(unsigned y=0;y<tex_side;++y) for(unsigned x=0;x<tex_side;++x) {
        const auto p=texture_colour(0,(y/4)*2+x/4);
        for(unsigned c=0;c<4;++c) data[(y*tex_side+x)*4+c]=p[c];
    }
    constexpr std::uint16_t endpoint[]={0xf800,0x07e0,0x001f,0xffe0};
    for(unsigned format=1;format<texture_count;++format) for(unsigned q=0;q<4;++q) {
        const unsigned block_size=format==1?8:16;
        auto* block=data.data()+format*staging_stride+q*block_size;
        if(format==2) {
            const auto nibble=texture_colour(format,q)[3]/17;
            for(unsigned k=0;k<8;++k) block[k]=std::uint8_t(nibble|(nibble<<4));
        }
        if(format==3) block[0]=texture_colour(format,q)[3]; // indici alpha=0
        auto* color=block+(format==1?0:8);
        // Il formato dei blocchi BC è LE, indipendentemente da CPU, come da Vulkan.
        color[0]=std::uint8_t(endpoint[q]);color[1]=std::uint8_t(endpoint[q]>>8);
        if(format==1&&q==3) {
            color[0]=0;color[1]=0;color[2]=0xff;color[3]=0xff;
            for(unsigned k=4;k<8;++k) color[k]=0xff; // indice 3 -> trasparenza
        }
    }
    return data;
}
struct TextureVerdict { unsigned interior=0, exterior=0, errors=0; };
constexpr TextureVerdict check_texture(unsigned format,const std::uint8_t* bytes,std::size_t n,bool scaled=false) {
    TextureVerdict v{};
    if(format>=texture_count||!bytes||n!=frame_side*frame_side*4){v.errors=1;return v;}
    for(unsigned y=0;y<frame_side;++y) for(unsigned x=0;x<frame_side;++x) {
        Pixel expected{};
        // Quad da (8,8) a (56,56); guard band di due pixel sul bordo/mezzeria.
        const bool inside=x>=10&&x<54&&y>=10&&y<54&&(x<30||x>=34)&&(y<30||y>=34);
        const bool outside=x<6||x>=58||y<6||y>=58;
        if(inside) {
            expected=texture_colour(format,(y>=32?2:0)+(x>=32?1:0));++v.interior;
            if(scaled) {
                // UBO b1 del gate HLSL: RGB scale (0.5,1,0.25), alpha invariato.
                expected[0]=std::uint8_t((expected[0]+2)/4);
                expected[2]=std::uint8_t((expected[2]+1)/2);
            }
        } else if(outside) {
            expected={0,0,0,255};++v.exterior;
        } else continue;
        const auto* p=bytes+(y*frame_side+x)*4;
        bool wrong=false;
        for(unsigned c=0;c<4;++c) {
            const int delta=int(p[c])-expected[c]; if(delta<-2||delta>2) wrong=true;
        }
        if(wrong) ++v.errors;
    }
    return v;
}
}
