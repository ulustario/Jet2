#include "../../../src/JSRF/Files/Xbox360MissionDat.hpp"
#include <array>
#include <cassert>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main(){
    constexpr unsigned record=0xE0,total=record+8;
    std::array<std::uint8_t,total+1> a{};auto raw=a.data()+1;Writer w(raw,total);
    auto u=[&](unsigned at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    u(0,1);u(4,record);u(8,3);u(12,0x12345678);
    assert(w.floating(16,Order::Little,-1.25f));u(record,0xFFFFFFFF);
    std::vector<MissionTagRecord> plan;
    auto before=a;assert(mission_dat_plan(raw,total,4,plan)&&a==before&&plan.size()==1);
    assert(plan[0].index==1&&plan[0].matrix[0]==-1.25f&&plan[0].mesh.size==0x90&&plan[0].unused==0x12345678);
    u(4,0);assert(!mission_dat_plan(raw,total,4,plan));a=before;
    u(0,4);assert(!mission_dat_plan(raw,total,4,plan));a=before;
    assert(!mission_dat_plan(raw,record+3,4,plan));
    u(record,1);assert(!mission_dat_plan(raw,total,4,plan));a=before;
    assert(!mission_dat_plan(raw,total,65537,plan));
    std::puts("Xbox360 mission tag record bounded head/mesh spans PASS");
    return 0;
}
