#pragma once
#include <cstdint>
#include <cstddef>
namespace jet2::xbox360::graphics {
// Triangolo 64x64: apice (32,8), base (8,56)-(56,56).
// Pesi baricentrici in unità 1/192, calcolati ai centri pixel.
struct TriangleVerdict { unsigned interior=0, exterior=0, covered=0, errors=0; };
constexpr TriangleVerdict check_triangle(const std::uint8_t* image,std::size_t bytes) {
    TriangleVerdict v{};
    if(!image || bytes!=64*64*4) {v.errors=1; return v;}
    for(int y=0;y<64;++y) for(int x=0;x<64;++x) {
        const auto* p=image+(y*64+x)*4;
        const int r=222-4*y, b=4*x-126+(192-r)/2, g=192-r-b;
        // La divisione intera è esatta (r pari). Guard band di circa 3 pixel:
        // non pretendiamo copertura identica lungo i bordi fra GPU diverse.
        const bool inside=r>=12 && g>=12 && b>=12;
        const bool outside=r<=-12 || g<=-12 || b<=-12;
        const bool black=p[0]==0&&p[1]==0&&p[2]==0&&p[3]==255;
        if(!black) ++v.covered;
        if(inside) {
            ++v.interior;
            const int expected[]={ (255*b+96)/192,(255*g+96)/192,(255*r+96)/192 };
            bool wrong=p[3]!=255;
            for(unsigned c=0;c<3;++c) {
                const int delta=int(p[c])-expected[c];
                if(delta>12||delta<-12) wrong=true;
            }
            if(wrong) ++v.errors;
        } else if(outside) {
            ++v.exterior;
            if(!black) ++v.errors;
        } else if(p[3]!=255) ++v.errors;
    }
    if(v.covered<1024||v.covered>1280) ++v.errors;
    return v;
}
}
