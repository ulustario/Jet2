#include "../../../src/JSRF/Files/Xbox360Mark.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int run_mark_endian_test(){
    std::array<std::uint8_t,41> a{};auto raw=a.data()+1;Writer w(raw,40);
    auto u=[&](unsigned at,std::uint32_t x){assert(w.integer(at,Order::Little,x));};
    u(4,1);u(16,32);u(24,8);u(32,1);u(36,0x1234);
    MarkPlan p;assert(mark_plan(raw,40,MarkPayload::Keys,137,p)&&p.records.size()==1);
    assert(!mark_plan(raw,39,MarkPayload::Keys,137,p));u(32,2);assert(!mark_plan(raw,40,MarkPayload::Keys,137,p));
    MarkPlan q;q.records.resize(279);
    std::uint8_t present=1;
    q.records[1]={&present,1};q.records[26]={&present,1};q.records[13]={&present,1};q.records[37]={&present,1};
    for(unsigned i=39;i<=198;++i)q.records[i]={&present,1};
    for(unsigned i=199;i<279;++i)q.records[i]={&present,1};
    assert(mark_texture_counts(q));
    q.records[0]={&present,1};assert(!mark_texture_counts(q));
    assert(mark_flat(0,8)&&!mark_flat(0,25)&&!mark_flat(1,48)&&mark_flat(2,11)&&mark_flat(3,3));
    assert(mark_fixed_texture_size(0x100000)&&!mark_fixed_texture_size(0xFFFFF));
    std::puts("Xbox360 graffiti keys, flags and texture slot counts PASS");
    return 0;
}

#ifndef JET2_ASSET_FIXTURE_GATE
int main(){return run_mark_endian_test();}
#endif
