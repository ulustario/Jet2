#include "../../../src/JSRF/Files/Xbox360Icons.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main(){
    std::array<std::uint8_t,241> a{};auto raw=a.data()+1;Writer w(raw,240);
    auto u=[&](unsigned at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    u(4,3);
    const unsigned bases[]={64,112,176},sizes[]={48,64,64};
    for(unsigned i=0;i<3;i++){u(16+i*16,bases[i]);u(20+i*16,i==2?0:32+i*16);u(24+i*16,sizes[i]);}
    for(unsigned i=0;i<3;i++){
        unsigned count=i?3:2;auto base=bases[i];u(base+4,count);
        for(unsigned j=0;j<count;j++)u(base+20+j*16,j+1==count?0:32+j*16);
    }
    IconPlan p{};auto before=a;assert(icon_plan(raw,240,p)&&a==before&&!p.textures[0].data&&!p.keys[1].data);
    assert(!icon_plan(raw,239,p));u(116,4);assert(!icon_plan(raw,240,p));a=before;
    u(132,16);assert(!icon_plan(raw,240,p));a=before;
    MapSpan spans[5]{};assert(ending_texture_plan(raw+64,48,spans));
    u(68,6);assert(!ending_texture_plan(raw+64,48,spans));
    std::puts("Xbox360 icon/end credits bounded groups PASS");
}
