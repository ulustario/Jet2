#include "../../../src/JSRF/Files/Xbox360MiscDat.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int run_misc_dat_endian_test(){
    std::array<std::uint8_t,161> a{};auto raw=a.data()+1;Writer w(raw,160);
    auto u=[&](unsigned at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    u(4,8);
    for(unsigned i=0;i<8;i++)u(20+i*16,i==7?0:32+i*16);
    MiscDatPlan p;assert(misc_dat_plan(raw,160,p));assert(!misc_dat_plan(raw,143,p));
    u(4,9);assert(!misc_dat_plan(raw,160,p));
    assert(misc_model_outline(0)&&misc_model_outline(0x11)&&!misc_model_outline(10));
    assert(misc_model_skin(4)&&misc_model_skin(0x10)&&misc_model_mode(2)==-1&&misc_model_mode(4)==5);
    std::puts("Xbox360 Misc DAT groups and model flags PASS");
    return 0;
}

#ifndef JET2_ASSET_FIXTURE_GATE
int main(){return run_misc_dat_endian_test();}
#endif
