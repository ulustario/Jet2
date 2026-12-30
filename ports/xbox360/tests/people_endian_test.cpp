#include "../../../src/JSRF/Files/Xbox360Map.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main(){
    std::array<std::uint8_t,121> a{};auto raw=a.data()+1;Writer w(raw,120);
    auto u=[&](unsigned at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    u(4,3);
    for(unsigned i=0;i<3;i++){u(16+i*16,64+i*16);u(20+i*16,i==2?0:32+i*16);u(24+i*16,16);}
    MapPlan p;assert(map_plan(raw,112,true,p,true,false,true)&&p.groups.size()==3&&p.groups[2].kind==MapKind::Motion);
    assert(map_plan(raw,112,true,p)&&p.groups[2].kind==MapKind::Table);
    assert(!map_plan(raw,111,true,p,true,false,true));u(100,1);assert(!map_plan(raw,112,true,p,true,false,true));
    std::puts("Xbox360 People motion groups bounded PASS");
    return 0;
}
