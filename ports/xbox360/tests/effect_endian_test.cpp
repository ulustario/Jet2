#include "../../../src/JSRF/Files/Xbox360Effect.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int run_effect_endian_test(){
    constexpr std::size_t paramsAt=64,tex=64+8+0x670,model=tex+32,total=model+32;
    std::array<std::uint8_t,total+1> a{};auto raw=a.data()+1;Writer w(raw,total);
    auto u=[&](unsigned at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    u(20,tex);u(paramsAt+4,1);u(tex+4,model);u(model+4,0);
    // param block starts +0xC after params section header
    raw[paramsAt+12+0x20]=0xAA;
    assert(w.floating(paramsAt+12+0x100,Order::Little,-1.25f));u(paramsAt+12+0x658,0xDEADBEEF);
    EffectDatPlan p;auto before=a;
    assert(effect_dat_plan(raw,total,false,1,p)&&p.records[0].params.size()==1&&a==before);
    std::array<std::uint8_t,0x66C> dest{};assert(effect_params_native(p.records[0].params[0],dest.data()));
    float f=0;std::memcpy(&f,dest.data()+0x100,4);assert(f==-1.25f&&dest[0x20]==0xAA);
    std::uint32_t x=1;std::memcpy(&x,dest.data()+0x658,4);assert(x==0);
    u(20,16);assert(!effect_dat_plan(raw,total,false,1,p));a=before;
    u(paramsAt+4,0xFFFFFFFF);assert(!effect_dat_plan(raw,total,false,1,p));a=before;
    assert(!effect_dat_plan(raw,total-1,false,1,p));
    std::array<std::uint8_t,81> b{};auto br=b.data()+1;Writer bw(br,80);
    assert(bw.integer(20,Order::Little,std::uint32_t(48)));
    std::vector<EffectBinRecordPlan> bp;assert(effect_bin_plan(br,80,1,bp)&&bp.size()==1);
    assert(!effect_bin_plan(br,79,1,bp));
    // Event group wraps the same record inside an additional inline section.
    std::array<std::uint8_t,total+33> ev{};auto er=ev.data()+1;Writer ew(er,total+32);
    assert(ew.integer(4,Order::Little,std::uint32_t(1)));a=before;
    std::memcpy(er+32,raw,total);
    std::vector<EffectRecordPlan> ed;std::vector<EffectBinRecordPlan> eb;
    assert(event_effect_plan(er,total+32,false,0,ed,eb)&&ed.size()==1&&ed[0].params.size()==1);
    assert(!event_effect_plan(er,total+31,false,0,ed,eb));assert(ed.size()==1);
    std::array<std::uint8_t,113> evbin{};auto ebr=evbin.data()+1;Writer ebw(ebr,112);
    assert(ebw.integer(4,Order::Little,std::uint32_t(1)));
    std::memcpy(ebr+32,br,80);
    assert(event_effect_plan(ebr,112,true,1,ed,eb)&&eb.size()==1);
    assert(!event_effect_plan(ebr,112,true,2,ed,eb));
    assert(!event_effect_plan(ebr,111,true,1,ed,eb));
    std::puts("Xbox360 particle data inline sections and typed/raw params PASS");
    return 0;
}

#ifndef JET2_ASSET_FIXTURE_GATE
int main(){return run_effect_endian_test();}
#endif
