#include "../../../src/JSRF/Files/Xbox360Enemy.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int run_enemy_endian_test(){
    std::array<std::uint8_t,113> a{};auto raw=a.data()+1;Writer w(raw,112);
    auto u=[&](unsigned at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    u(0x10,0x20);u(0x14,0x18);u(0x18,0x40);u(0x24,1);u(0x44,2);u(0x54,0x20);
    MapPlan p;assert(enemy_dat_plan(raw,112,0,p)&&p.groups[0].entries.size()==1&&p.groups[1].entries.size()==2);
    assert(!enemy_dat_plan(raw,112,14,p)&&!enemy_dat_plan(raw,112,23,p));
    u(0x54,0x10);assert(!enemy_dat_plan(raw,112,0,p));u(0x54,0x20);
    assert(!enemy_dat_plan(raw,111,0,p));
    u(0x18,0x20);assert(!enemy_dat_plan(raw,112,0,p));
    assert(enemy_model_flag_count(0)==2&&enemy_model_flag_count(19)==16&&enemy_model_flag_count(24)==0);
    std::puts("Xbox360 Enemy DAT indirect offset and flags count bounds PASS");
    return 0;
}

#ifndef JET2_ASSET_FIXTURE_GATE
int main(){return run_enemy_endian_test();}
#endif
