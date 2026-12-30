#include "../../../src/JSRF/Files/Xbox360EventAssets.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int run_event_assets_endian_test(){
    std::array<std::uint8_t,289> a{};auto p=a.data()+1;Writer w(p,288);
    for(unsigned i=0;i<8;++i)assert(w.integer(20+32*i,Order::Little,std::uint32_t(48+32*i)));
    MapSpan spans[9]{};assert(event_bin_sections(p,288,spans));
    assert(spans[0].data==p+32&&spans[8].size==0);
    assert(!event_bin_sections(p,271,spans));
    assert(w.integer(20,Order::Little,std::uint32_t(16)));assert(!event_bin_sections(p,288,spans));
    constexpr size_t cloth=32+0x1648,bytes=cloth+0x250;
    std::array<std::uint8_t,bytes+1> x{};auto src=x.data()+1;Writer xw(src,bytes);
    assert(xw.floating(cloth+4,Order::Little,1.25f));src[cloth+0x44]=0xAA;
    std::vector<std::uint8_t> native;
    assert(event_cloth_data({src,bytes},1,native));
    float f=0;memcpy(&f,native.data()+0x1648+4,4);assert(f==1.25f&&native[0x1648+0x44]==0xAA);
    assert(!event_cloth_data({src,bytes-1},1,native));assert(!event_cloth_data({src,bytes},2,native));
    assert(event_cloth_data({src,0},0,native)&&native.empty());
    std::puts("Xbox360 Event BIN section and cloth conversion PASS");
    return 0;
}

#ifndef JET2_ASSET_FIXTURE_GATE
int main(){return run_event_assets_endian_test();}
#endif
