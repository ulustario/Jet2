#include "../../../src/JSRF/Files/Xbox360Objects.hpp"
#include <cassert>
#include <array>
#include <cstdio>
using namespace jet2::xbox360::disc;
int main(){
    std::array<std::uint8_t,65> r{};auto raw=r.data()+1;Writer w(raw,64);
    assert(w.integer(0,Order::Little,std::uint32_t(0x12345678)));raw[0x30]=0xAA;
    auto p=copy_object_records(raw,64,stage_record_stride(0),0x30);assert(p&&p[0x30]==0xAA);
    std::uint32_t x=0;std::memcpy(&x,p,4);assert(x==0x12345678);::operator delete(p);
    assert(!copy_object_records(raw,63,0x40,0x30));
    assert(!copy_object_records(raw,64,stage_record_stride(3),0));
    std::array<std::uint8_t,37> rail{};auto rr=rail.data()+1;Writer rw(rr,36);
    assert(rw.integer(0,Order::Little,std::uint32_t(12)));assert(rw.integer(4,Order::Little,std::uint32_t(1)));
    std::uint32_t off=0,count=0;assert(object_rail_plan(rr,36,off,count)&&off==12&&count==1);
    assert(!object_rail_plan(rr,35,off,count));assert(object_rail_slot(2,4)&&!object_rail_slot(2,5)&&object_rail_slot(3,0x12));
    std::array<std::uint8_t,41> track{};auto tr=track.data()+1;Writer tw(tr,40);
    assert(tw.integer(0,Order::Little,std::uint32_t(2)));assert(tw.integer(4,Order::Little,std::uint32_t(100)));assert(tw.integer(24,Order::Little,std::uint32_t(100)));
    assert(car_track_valid(tr,40)&&!car_track_valid(tr,39));
    assert(tw.integer(24,Order::Little,std::uint32_t(0)));assert(!car_track_valid(tr,40));
    constexpr unsigned size=0xB8+0xA8+0x50+0x90+0x40;
    std::array<std::uint8_t,size+1> tag{};auto tg=tag.data()+1;Writer gw(tg,size);
    auto u=[&](unsigned at,std::uint32_t v){assert(gw.integer(at,Order::Little,v));};
    u(0x9C,0xB8);u(0xA0,1);u(0xAC,0x160);u(0xB0,0x1B0);u(0xB4,0x240);
    ObjectTagPlan tp;assert(object_tag_plan(tg,size,tp)&&tp.count==1&&tp.points==0x160);
    assert(!object_tag_plan(tg,size-1,tp));
    u(0xAC,0xB8);assert(!object_tag_plan(tg,size,tp));
    std::puts("Xbox360 stage/car typed BIN records/rail/track/tag bounds PASS");
    return 0;
}
