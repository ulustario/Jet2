#include "../../../src/JSRF/Files/Xbox360Garage.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main(){
    std::array<std::uint8_t,24*40+1> cells{};auto c=cells.data()+1;Writer cw(c,cells.size()-1);
    for(std::size_t i=0;i<24;i++){
        assert(cw.integer(i*40,Order::Little,std::uint32_t(i)));
        assert(cw.integer(i*40+4,Order::Little,std::uint32_t(23-i)));
        assert(cw.integer(i*40+12,Order::Little,std::int32_t(-1)));
        for(unsigned j=0;j<4;j++)assert(cw.integer(i*40+16+j*4,Order::Little,std::uint32_t((i+j)%24)));
    }
    auto before=cells;
    auto p=copy_garage_table(1,0,c,cells.size()-1);assert(p&&cells==before);
    std::int32_t val=0;std::memcpy(&val,p+12,4);assert(val==-1);::operator delete(p);
    assert(!copy_garage_table(1,0,c,cells.size()-2));
    assert(cw.integer(16,Order::Little,std::uint32_t(24)));
    assert(!copy_garage_table(1,0,c,cells.size()-1));cells=before;
    std::array<std::uint8_t,24*7*4> stats{};
    Writer w(stats.data(),stats.size());assert(w.floating(0,Order::Little,0.25f));
    p=copy_garage_table(1,4,stats.data(),stats.size());assert(p);float v=0;std::memcpy(&v,p,4);assert(v==0.25f);::operator delete(p);
    std::array<std::uint8_t,24*12> cellPos{};
    std::array<std::uint8_t,8*12> playerPos{};
    std::array<std::uint8_t,28*12> statPos{};
    std::vector<MapSpan> tables={{c,cells.size()-1},{cellPos.data(),cellPos.size()},{playerPos.data(),playerPos.size()},{statPos.data(),statPos.size()},{stats.data(),stats.size()}};
    assert(garage_tables_valid(1,tables));tables.pop_back();assert(!garage_tables_valid(1,tables));
    std::array<std::uint8_t,39*16> roboy{};assert(garage_table_valid(0,0,roboy.data(),roboy.size()));
    Writer rw(roboy.data(),roboy.size());assert(rw.integer(4,Order::Little,std::uint32_t(14)));assert(!garage_table_valid(0,0,roboy.data(),roboy.size()));
    std::array<std::uint8_t,113> section{};auto raw=section.data()+1;Writer sw(raw,112);
    auto u=[&](std::size_t off,std::uint32_t x){assert(sw.integer(off,Order::Little,x));};
    u(4,3);
    for(unsigned i=0;i<3;i++){u(16+i*16,64+i*16);u(16+i*16+4,i==2?0:32+i*16);u(16+i*16+8,16);}
    MapPlan plan;assert(garage_plan(raw,112,false,plan)&&plan.groups.size()==3&&plan.groups[1].kind==MapKind::Texture&&plan.groups[2].kind==MapKind::Model);
    assert(!garage_plan(raw,111,false,plan));u(4,2);assert(!garage_plan(raw,112,false,plan));
    assert(garage_flat_model(0,0x44)&&garage_flat_model(1,9)&&!garage_flat_model(1,0xD)&&!garage_flat_model(0,0xD));
    std::puts("Xbox360 Garage tables, model flags and triple sections PASS");
}
