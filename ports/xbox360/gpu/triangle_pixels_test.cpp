#include "triangle_pixels.hpp"
#include <array>
using namespace jet2::xbox360::graphics;
constexpr auto raster(bool triangle,bool swap=false,bool inverted=false) {
    std::array<std::uint8_t,64*64*4> pixels{};
    for(int y=0;y<64;++y) for(int x=0;x<64;++x) {
        const double px=x+0.5, py=(inverted?63-y:y)+0.5;
        auto* p=pixels.data()+(y*64+x)*4;
        p[3]=255;
        const double red=(56.0-py)/48.0;
        const double blue=(px-(32.0-0.5*(py-8.0)))/48.0;
        const double green=1.0-red-blue;
        if(triangle && red>=0 && blue>=0 && green>=0) {
            p[0]=std::uint8_t((swap?red:blue)*255+0.5);
            p[1]=std::uint8_t(green*255+0.5);
            p[2]=std::uint8_t((swap?blue:red)*255+0.5);
        }
    }
    return pixels;
}
constexpr auto good=raster(true);
constexpr auto blank=raster(false);
constexpr auto swapped=raster(true,true);
constexpr auto upside_down=raster(true,false,true);
constexpr auto verdict=check_triangle(good.data(),good.size());
static_assert(verdict.errors==0&&verdict.interior>750&&verdict.exterior>2400);
static_assert(check_triangle(blank.data(),blank.size()).errors>0);
static_assert(check_triangle(swapped.data(),swapped.size()).errors>0);
static_assert(check_triangle(upside_down.data(),upside_down.size()).errors>0);
static_assert(check_triangle(good.data(),good.size()-4).errors>0);
int main(){return verdict.errors?1:0;}
