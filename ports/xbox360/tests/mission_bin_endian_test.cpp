#include "../../../src/JSRF/Files/Xbox360MissionBin.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int run_mission_bin_endian_test(){
    std::array<std::uint8_t,1025> a{};auto raw=a.data()+1;Writer w(raw,1024);
    auto u=[&](unsigned at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    u(0,5);raw[0x19C]=0xAA;raw[0x124]=0xCD;
    u(0x34,0x220);u(0x38,1);u(0x220,17);u(0x224,3);
    u(0x228,0x240);u(0x22C,1);u(0x240,0x12345678);
    u(0x174,0x250);u(0x178,1);u(0x250,0x240);u(0x254,1);
    u(0x260,0xC0);u(0x264,0x2B0);std::memcpy(raw+0x2B0,"hello",6);
    // Pedestrian: byte fields, pointer to XYZ, angles, terminator.
    u(0x9C,0x2C0);u(0xA0,1);u(0x2C0,0x2D0);u(0x2C4,2);
    raw[0x2D0]=1;raw[0x2D1]=2;raw[0x2D3]=1;u(0x2D4,0x310);u(0x2D8,0x1234);
    raw[0x2E4]=0xFF;assert(w.floating(0x310,Order::Little,1.25f));
    // Recording 4 WORD, sentinel bit15: non DWORD swap.
    u(0xE4,0x320);u(0xE8,1);u(0x320,0x330);
    assert(w.integer(0x364,Order::Little,std::uint16_t(0x8002)));
    assert(w.integer(0x366,Order::Little,std::uint16_t(0x1234)));
    MissionBinPlan p;auto before=a;assert(mission_bin_plan(raw,1024,p)&&a==before);
    std::array<std::uint8_t,1024> dest{};assert(normalize_mission_bin(raw,1024,p,dest.data()));
    std::uint32_t x=0;std::memcpy(&x,dest.data()+0x240,4);assert(x==0x12345678);
    std::memcpy(&x,dest.data()+0x35C,4);assert(x==0x364);
    std::uint16_t h=0;std::memcpy(&h,dest.data()+0x366,2);assert(h==0x1234);
    assert(dest[0x19C]==0xAA&&dest[0x124]==0xCD&&dest[0x2D1]==2&&!std::memcmp(dest.data()+0x2B0,"hello",6));
    u(0x264,0x240);assert(!mission_bin_plan(raw,1024,p));a=before;
    u(0x38,0xFFFFFFFE);assert(!mission_bin_plan(raw,1024,p));a=before;
    u(0x50,1);assert(!mission_bin_plan(raw,1024,p));a=before; // tabella enemy senza offset non valida.
    assert(!mission_bin_plan(raw,0x367,p));
    std::puts("Xbox360 mission script resources, pedestrian, record and raw bytes PASS");
    return 0;
}

#ifndef JET2_ASSET_FIXTURE_GATE
int main(){return run_mission_bin_endian_test();}
#endif
